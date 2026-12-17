/*
 * PowerPlay — a radio stream over HTTP(S), as a BDataIO for BMediaFile.
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#include "HttpStream.h"

#include <Application.h>
#include <Autolock.h>
#include <Directory.h>
#include <File.h>
#include <NodeInfo.h>
#include <HttpFields.h>
#include <HttpRequest.h>
#include <HttpSession.h>
#include <Url.h>

#include <deque>
#include <string>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "Constants.h"
#include "Icy.h"
#include "Stations.h"

using namespace BPrivate::Network;


// Unread audio while paused is let go with the connection (Player closes a
// paused live stream), so this only covers a server's first burst.
static const size_t kMaxBuffered = 8 * 1024 * 1024;
// A remote file larger than this isn't fetched (it would wait, and fill
// the disk)
static const long long kMaxDownload = 500LL * 1024 * 1024;
// No data for this long: the station is gone.
static const bigtime_t kStallTimeout = 15000000;

// One for the app, never deleted, and no request is cancelled: in
// R1/beta6 a Cancel() racing a request's end frees it twice. A request is
// stopped by its writer failing instead.
// Some servers (Wikimedia's) refuse a request that doesn't say who's asking,
// and netservices sends no User-Agent of its own
static const char* kUserAgent
	= kAppName " (https://github.com/idumych/powerplay)";


static status_t
http_error(const BHttpStatus& status)
{
	return status.code == 404 ? B_ENTRY_NOT_FOUND
		: status.code == 401 || status.code == 403 ? B_PERMISSION_DENIED
		: B_ERROR;
}


static BHttpSession&
Session()
{
	static BHttpSession* session = new BHttpSession();
	return *session;
}


// What the session writes and Read() takes, shared: the session keeps its
// writer until the request ends, which may be after the HttpStream is gone.
struct HttpStream::Buffer {
	Buffer() : data(create_sem(0, "PowerPlay stream data")) {}
	~Buffer() { delete_sem(data); }

	void Wake() { release_sem_etc(data, 1, B_DO_NOT_RESCHEDULE); }

	BLocker				lock;
	std::deque<char>	bytes;
	sem_id				data;
	bool				ended = false;
	bool				aborted = false;
};


namespace {

// The session's end of the buffer; deleted when the request ends.
class Writer : public BDataIO {
public:
	Writer(std::shared_ptr<HttpStream::Buffer> buffer) : fBuffer(buffer) {}

	~Writer()
	{
		BAutolock _(fBuffer->lock);
		fBuffer->ended = true;
		fBuffer->Wake();
	}

	ssize_t Write(const void* buffer, size_t size)
	{
		BAutolock _(fBuffer->lock);
		// An error stops the request
		if (fBuffer->aborted)
			return B_CANCELED;
		if (fBuffer->bytes.size() + size > kMaxBuffered)
			return B_NO_MEMORY;
		const char* bytes = (const char*)buffer;
		fBuffer->bytes.insert(fBuffer->bytes.end(), bytes, bytes + size);
		fBuffer->Wake();
		return size;
	}

private:
	std::shared_ptr<HttpStream::Buffer> fBuffer;
};

}


HttpStream::HttpStream(const char* url)
	:
	fUrl(url),
	fBuffer(std::make_shared<Buffer>()),
	fRecordLock("PowerPlay recording"),
	fRecordFile(NULL)
{
}


HttpStream::~HttpStream()
{
	Abort();
	_EndRecordingFile();
}


status_t
HttpStream::Open(bool& live)
{
	BUrl url(fUrl.String(), false);
	if (!url.IsValid())
		return B_BAD_VALUE;
	try {
		BHttpRequest request(url);
		request.SetFields({{"Icy-MetaData", "1"}, {"User-Agent", kUserAgent}});
		// Lent to the session, which deletes it when the request ends
		BExclusiveBorrow<BDataIO> writer(new Writer(fBuffer));
		fResult.emplace(Session().Execute(std::move(request),
			BBorrow<BDataIO>(writer)));

		const BHttpStatus& status = fResult->Status();
		if (status.StatusClass() != BHttpStatusClass::Success)
			return http_error(status);

		const BHttpFields& fields = fResult->Fields();
		auto metaInterval = fields.FindField("icy-metaint");
		live = fields.FindField("Content-Length") == fields.end()
			|| metaInterval != fields.end()
			|| fields.FindField("icy-name") != fields.end();
		if (metaInterval != fields.end()) {
			int interval = atoi(std::string(metaInterval->Value()).c_str());
			if (interval > 0)
				fDeframer.emplace(interval);
		}
		// A file is fetched whole before it plays: not a huge one
		auto length = fields.FindField("Content-Length");
		if (!live && length != fields.end()
			&& atoll(std::string(length->Value()).c_str()) > kMaxDownload)
			return B_FILE_TOO_LARGE;
		auto field = [&fields](const char* name) {
			auto found = fields.FindField(name);
			return found != fields.end()
				? BString(std::string(found->Value()).c_str()) : BString();
		};
		fName = field("icy-name");
		fGenre = field("icy-genre");
		fBitrate = field("icy-br");
		if (!fBitrate.IsEmpty())
			fBitrate << " kbit/s";
		fContentType = field("Content-Type");
	} catch (...) {
		// netservices throws for a host it can't reach, a bad reply...
		return B_ERROR;
	}
	return B_OK;
}


status_t
HttpStream::Download(const char* path)
{
	Abort();
	BFile* file = new BFile(path, B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status_t status = file->InitCheck();
	if (status != B_OK) {
		delete file;
		return status;
	}
	try {
		BExclusiveBorrow<BDataIO> target(file);
		BHttpRequest request(BUrl(fUrl.String(), false));
		request.SetFields({{"User-Agent", kUserAgent}});
		BHttpResult result = Session().Execute(std::move(request),
			BBorrow<BDataIO>(target));
		if (result.Status().StatusClass() != BHttpStatusClass::Success)
			return http_error(result.Status());
		result.Body();	// waits for the end
	} catch (...) {
		return B_ERROR;
	}
	return B_OK;
}


void
HttpStream::Abort()
{
	BAutolock _(fBuffer->lock);
	fBuffer->aborted = true;
	fBuffer->Wake();
}


// The end of the stream, however it ends, is 0, never an error: Haiku's
// media kit (DataIOAdapter) takes a negative result for a size, and copies
// gigabytes.
ssize_t
HttpStream::Read(void* buffer, size_t size)
{
	ssize_t read = _Read(buffer, size);
	return read > 0 ? read : 0;
}


ssize_t
HttpStream::_Read(void* buffer, size_t size)
{
	if (!fDeframer) {
		ssize_t read = _ReadRaw(buffer, size);
		_Record(buffer, read);
		return read;
	}

	// The station's bytes, less its metadata, a piece at a time
	while (fAudio.empty()) {
		uint8 raw[4096];
		ssize_t read = _ReadRaw(raw, sizeof(raw));
		if (read <= 0)
			return read;
		std::vector<std::string> titles;
		fDeframer->Feed(raw, read, fAudio, titles);
		for (const std::string& title : titles)
			_TitleChanged(title.c_str());
	}
	size_t count = std::min(size, fAudio.size());
	memcpy(buffer, fAudio.data(), count);
	fAudio.erase(0, count);
	_Record(buffer, count);
	return count;
}


void
HttpStream::SetRecording(const char* folder)
{
	BAutolock _(fRecordLock);
	_EndRecordingFile();
	fRecordFolder = folder;
	if (folder != NULL)
		_StartRecordingFile();
}


void
HttpStream::_Record(const void* buffer, ssize_t size)
{
	if (size <= 0)
		return;
	BAutolock _(fRecordLock);
	if (fRecordFile != NULL)
		fRecordFile->Write(buffer, size);
}


// A new file in the recording folder, named and tagged by the title.
// Call with fRecordLock held.
void
HttpStream::_EndRecordingFile()
{
	if (fRecordFile == NULL)
		return;
	off_t size = 0;
	fRecordFile->GetSize(&size);
	delete fRecordFile;
	fRecordFile = NULL;
	// Stopped as a song began: nothing to keep
	if (size == 0)
		BEntry(fRecordPath.String()).Remove();
}


void
HttpStream::_StartRecordingFile()
{
	_EndRecordingFile();
	if (fRecordFolder.IsEmpty()
		|| create_directory(fRecordFolder.String(), 0755) != B_OK)
		return;

	// The extension and type the station sends
	BString type(fContentType);
	int32 semicolon = type.FindFirst(';');
	if (semicolon >= 0)
		type.Truncate(semicolon);
	type.Trim();
	const char* extension = type == "audio/mpeg" ? "mp3"
		: type == "audio/aac" || type == "audio/aacp" ? "aac"
		: type == "audio/ogg" || type == "application/ogg" ? "ogg"
		: type == "audio/flac" ? "flac" : "audio";

	BString base(fTitle.IsEmpty() ? fName : fTitle);
	if (base.IsEmpty())
		base = "Radio";
	base.ReplaceAll('/', '-');
	base.Truncate(B_FILE_NAME_LENGTH - 16);
	BDirectory folder(fRecordFolder.String());
	BString name;
	name.SetToFormat("%s.%s", base.String(), extension);
	for (int32 n = 2; folder.Contains(name.String()); n++)
		name.SetToFormat("%s %" B_PRId32 ".%s", base.String(), n, extension);

	fRecordPath.SetToFormat("%s/%s", fRecordFolder.String(), name.String());
	BFile* file = new BFile(fRecordPath.String(),
		B_WRITE_ONLY | B_CREATE_FILE | B_FAIL_IF_EXISTS);
	if (file->InitCheck() != B_OK) {
		delete file;
		return;
	}
	std::string splitArtist, splitSong;
	audio::SplitStreamTitle(fTitle.String(), splitArtist, splitSong);
	BString artist(splitArtist.c_str()), song(splitSong.c_str());
	if (!artist.IsEmpty())
		file->WriteAttrString("Audio:Artist", &artist);
	if (!song.IsEmpty())
		file->WriteAttrString("Media:Title", &song);
	if (!fName.IsEmpty())
		file->WriteAttrString("PowerPlay:station", &fName);
	if (!type.IsEmpty())
		BNodeInfo(file).SetType(type.String());
	fRecordFile = file;
}


// Waits for at least one byte; 0 at the end of the stream.
ssize_t
HttpStream::_ReadRaw(void* buffer, size_t size)
{
	bigtime_t giveUp = system_time() + kStallTimeout;
	for (;;) {
		{
			BAutolock _(fBuffer->lock);
			if (fBuffer->aborted)
				return B_CANCELED;
			std::deque<char>& bytes = fBuffer->bytes;
			if (!bytes.empty()) {
				size_t count = std::min(size, bytes.size());
				std::copy(bytes.begin(), bytes.begin() + count,
					(char*)buffer);
				bytes.erase(bytes.begin(), bytes.begin() + count);
				return count;
			}
			if (fBuffer->ended)
				return 0;
		}
		if (system_time() > giveUp)
			return B_TIMED_OUT;
		acquire_sem_etc(fBuffer->data, 1, B_RELATIVE_TIMEOUT, 100000);
	}
}


void
HttpStream::_TitleChanged(const char* title)
{
	{
		// Under the lock: SetRecording() reads it, from another thread
		BAutolock _(fRecordLock);
		if (fTitle == title)
			return;
		fTitle = title;
		// A song of its own: a file of its own
		if (fRecordFile != NULL)
			_StartRecordingFile();
	}
	BMessage message(kMsgStreamTitle);
	message.AddPointer("stream", this);
	message.AddString("title", title);
	be_app->PostMessage(&message);
}


namespace {

struct Fetch {
	BString	url;
	int32	generation;
};


status_t
fetch_thread(void* data)
{
	Fetch* fetch = (Fetch*)data;
	BMessage result(kMsgUrlFetched);
	result.AddInt32("generation", fetch->generation);

	HttpStream* stream = new HttpStream(fetch->url.String());
	bool live = false;
	status_t status = stream->Open(live);
	if (status == B_OK && live) {
		result.AddPointer("stream", stream);
		result.AddString("name", stream->StationName());
		result.AddString("genre", stream->Genre());
		result.AddString("bitrate", stream->Bitrate());
	} else {
		// Haiku's BMediaFile(BUrl) stalls seeking past what it has
		// fetched, so a file is fetched whole and played from disk.
		// shortcut: a superseded download still runs to its end.
		// Where only this user writes: a shared /tmp name could be another
		// user's file, or a link to one of ours
		BPath path;
		BString name;
		name.SetToFormat("%" B_PRId32 ".download", fetch->generation);
		if (status == B_OK && (status = cache_folder(path)) == B_OK)
			status = path.Append(name.String());
		if (status == B_OK)
			status = stream->Download(path.Path());
		delete stream;
		if (status == B_OK)
			result.AddString("path", path.Path());
		else if (path.InitCheck() == B_OK)
			unlink(path.Path());
	}
	result.AddInt32("error", status);
	be_app->PostMessage(&result);
	delete fetch;
	return B_OK;
}

}


void
FetchUrl(const char* url, int32 generation)
{
	Fetch* fetch = new Fetch{url, generation};
	thread_id thread = spawn_thread(fetch_thread, "PowerPlay fetch",
		B_NORMAL_PRIORITY, fetch);
	if (thread < 0 || resume_thread(thread) != B_OK) {
		delete fetch;
		BMessage result(kMsgUrlFetched);
		result.AddInt32("generation", generation);
		result.AddInt32("error", thread < 0 ? thread : B_ERROR);
		be_app->PostMessage(&result);
	}
}
