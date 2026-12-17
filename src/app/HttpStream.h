/*
 * PowerPlay — a radio stream over HTTP(S), as a BDataIO for BMediaFile.
 *
 * Asks for ICY metadata and takes it out of the audio, posting each new
 * title to the app (kMsgStreamTitle). Can record what it plays, a file per
 * title.
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#ifndef POWERPLAY_HTTP_STREAM_H
#define POWERPLAY_HTTP_STREAM_H

#include <DataIO.h>
#include <Locker.h>
#include <String.h>

#include <HttpResult.h>

#include "Icy.h"

class BFile;

#include <memory>
#include <string>
#include <optional>


class HttpStream : public BDataIO {
public:
								HttpStream(const char* url);
	virtual						~HttpStream();

			// Connects and reads the reply's headers. live: no length
			// given, or a radio server's (icy-) headers.
			status_t			Open(bool& live);
			// After Open() found a file, not a station: fetches it whole.
			status_t			Download(const char* path);
			// A Read() waiting for data returns at once, and from then on.
			void				Abort();

			// What the station says of itself (icy-name, icy-genre,
			// icy-br), after Open()
			const BString&		StationName() const { return fName; }
			const BString&		Genre() const { return fGenre; }
			const BString&		Bitrate() const { return fBitrate; }

			// Saves what's played into folder, a file per title (NULL
			// stops). Any thread.
			void				SetRecording(const char* folder);

	virtual	ssize_t				Read(void* buffer, size_t size);
	virtual	ssize_t				Write(const void* buffer, size_t size)
									{ return B_NOT_SUPPORTED; }

			struct Buffer;

private:
			ssize_t				_Read(void* buffer, size_t size);
			ssize_t				_ReadRaw(void* buffer, size_t size);
			void				_TitleChanged(const char* title);
			void				_Record(const void* buffer, ssize_t size);
			void				_StartRecordingFile();
			void				_EndRecordingFile();

			BString				fUrl;
			std::shared_ptr<Buffer> fBuffer;
			std::optional<BPrivate::Network::BHttpResult> fResult;
			// When the station sends metadata: its audio, taken out
			std::optional<audio::IcyDeframer> fDeframer;
			std::string			fAudio;
			BString				fTitle;
			BString				fName;
			BString				fGenre;
			BString				fBitrate;
			BString				fContentType;

			BLocker				fRecordLock;
			BString				fRecordFolder;
			BFile*				fRecordFile;
			BString				fRecordPath;
};


// In a thread of its own: connects to url and posts the app
// kMsgUrlFetched with "generation", and "stream" (a live HttpStream, the
// app's to delete), "path" (a file fetched whole) or "error".
void FetchUrl(const char* url, int32 generation);

#endif	// POWERPLAY_HTTP_STREAM_H
