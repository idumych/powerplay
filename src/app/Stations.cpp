/*
 * PowerPlay — radio stations as files, as People files are people.
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#include "Stations.h"

#include <Application.h>
#include <ByteOrder.h>
#include <DataIO.h>
#include <Directory.h>
#include <File.h>
#include <fs_attr.h>
#include <fs_index.h>
#include <FindDirectory.h>
#include <Menu.h>
#include <MenuItem.h>
#include <MimeType.h>
#include <NodeInfo.h>
#include <Query.h>
#include <Resources.h>
#include <Roster.h>
#include <TypeConstants.h>
#include <Volume.h>
#include <VolumeRoster.h>

#include <algorithm>
#include <map>
#include <string.h>
#include <time.h>
#include <vector>

#include "Constants.h"
#include "Icy.h"
#ifndef APP_VOS
#include "HttpStream.h"

#include <Json.h>
#endif

const char* kStationType = "application/x-vnd.PowerPlay-station";
const char* kHeardType = "application/x-vnd.PowerPlay-heard";

static const char* kBookmarkType = "application/x-vnd.Be-bookmark";
static const char* kPlayedAttr = "PowerPlay:played";
static const char* kStationAttr = "PowerPlay:station";
// Songs heard kept in the log; the oldest go at launch
static const int32 kHeardKept = 1000;
static const int32 kRecentStations = 10;


namespace {

struct Column {
	const char*	name;
	const char*	label;
	type_code	type;
	bool		editable;
	int32		width;
};


const Column kStationColumns[] = {
	{"Media:Genre", "Genre", B_STRING_TYPE, true, 100},
	{"Audio:Artist", "Artist", B_STRING_TYPE, false, 130},
	{"Media:Title", "Now playing", B_STRING_TYPE, false, 170},
	{"Audio:Bitrate", "Bit rate", B_STRING_TYPE, true, 70},
	{"META:url", "URL", B_STRING_TYPE, true, 220},
	{kPlayedAttr, "Last played", B_TIME_TYPE, false, 130},
	{"PowerPlay:about", "About", B_STRING_TYPE, true, 250},
};
const int32 kStationColumnCount
	= sizeof(kStationColumns) / sizeof(kStationColumns[0]);

const Column kHeardColumns[] = {
	{"Audio:Artist", "Artist", B_STRING_TYPE, false, 150},
	{"Media:Title", "Title", B_STRING_TYPE, false, 200},
	{kStationAttr, "Station", B_STRING_TYPE, false, 130},
	{kPlayedAttr, "Heard", B_TIME_TYPE, false, 130},
};
const int32 kHeardColumnCount
	= sizeof(kHeardColumns) / sizeof(kHeardColumns[0]);


void
set_columns(BMimeType& type, const Column* columns, int32 count)
{
	BMessage info;
	for (int32 i = 0; i < count; i++) {
		info.AddString("attr:name", columns[i].name);
		info.AddString("attr:public_name", columns[i].label);
		info.AddInt32("attr:type", columns[i].type);
		info.AddBool("attr:viewable", true);
		info.AddBool("attr:editable", columns[i].editable);
		info.AddInt32("attr:width", columns[i].width);
		info.AddInt32("attr:alignment", B_ALIGN_LEFT);
	}
	type.SetAttrInfo(&info);
}


void
install_type(const char* signature, const char* description,
	const Column* columns, int32 count, const void* icon, size_t iconSize)
{
	BMimeType type(signature);
	if (!type.IsInstalled())
		type.Install();
	type.SetShortDescription(description);
	type.SetPreferredApp(kAppSignature);
	set_columns(type, columns, count);
	if (icon != NULL)
		type.SetIcon((const uint8*)icon, iconSize);
}


// Tracker's hash of an attribute's name (Tracker's AttrHashString())
uint32
attribute_hash(const char* name, uint32 type)
{
	uint32 hash = 0;
	for (; *name != '\0'; name++) {
		hash = (hash << 7) ^ (hash >> 24);
		hash ^= *name;
	}
	hash ^= hash << 12;
	return (hash & ~0xff) | type;
}


void
write_tracker_string(BMallocIO& stream, const char* string)
{
	int32 length = strlen(string);
	stream.Write(&length, sizeof(length));
	stream.Write(string, length + 1);
}


// A folder of stations or songs opens in Tracker with their columns, as
// the People folder does: Tracker's own record of a folder's columns
// (_trk/columns_le, little-endian raw). Not when the folder has one: then
// they're how the user arranged them.
void
set_tracker_columns(const char* folder, const Column* columns, int32 count)
{
#if B_HOST_IS_LENDIAN
	BNode node(folder);
	attr_info info;
	if (node.InitCheck() != B_OK
		|| node.GetAttrInfo("_trk/columns_le", &info) == B_OK)
		return;
	BMallocIO stream;
	float offset = 50;
	for (int32 i = -1; i < count; i++) {
		// The name first, as in every folder
		Column name = {"_stat/name", "Name", B_STRING_TYPE, true, 160};
		const Column& column = i < 0 ? name : columns[i];
		uint32 key = attribute_hash("BColumn", B_OBJECT_TYPE);
		int32 version = 22;		// Tracker's kColumnStateArchiveVersion
		float width = column.width;
		alignment align = B_ALIGN_LEFT;
		uint32 hash = attribute_hash(column.name, column.type);
		uint32 type = column.type;
		bool statField = i < 0;
		bool editable = column.editable;
		stream.Write(&key, sizeof(key));
		stream.Write(&version, sizeof(version));
		write_tracker_string(stream, column.label);
		stream.Write(&offset, sizeof(offset));
		stream.Write(&width, sizeof(width));
		stream.Write(&align, sizeof(align));
		write_tracker_string(stream, column.name);
		stream.Write(&hash, sizeof(hash));
		stream.Write(&type, sizeof(type));
		stream.Write(&statField, sizeof(statField));
		stream.Write(&editable, sizeof(editable));
		write_tracker_string(stream, "");	// displayAs
		offset += width + 15;
	}
	node.WriteAttr("_trk/columns_le", B_RAW_TYPE, 0, stream.Buffer(),
		stream.BufferLength());
#endif
}




// The oldest songs heard beyond kHeardKept
void
prune_heard()
{
	BPath folder;
	if (heard_folder(folder) != B_OK)
		return;
	// Named by when they were heard, so by name is oldest first
	std::vector<BString> names;
	BDirectory directory(folder.Path());
	BEntry entry;
	char name[B_FILE_NAME_LENGTH];
	while (directory.GetNextEntry(&entry) == B_OK)
		if (entry.GetName(name) == B_OK)
			names.push_back(name);
	if ((int32)names.size() <= kHeardKept)
		return;
	std::sort(names.begin(), names.end());
	for (size_t i = 0; i < names.size() - kHeardKept; i++)
		BEntry(&directory, names[i].String()).Remove();
}


void
write_string(BNode& node, const char* attribute, const char* value)
{
	BString string(value);
	node.WriteAttrString(attribute, &string);
}


// Made unique with " 2", " 3"... and with no slashes
BString
unique_name(const BPath& folder, const char* name)
{
	BString base(name);
	base.ReplaceAll('/', '-');
	if (base.IsEmpty())
		base = "Station";
	base.Truncate(B_FILE_NAME_LENGTH - 8);
	BString unique(base);
	BDirectory directory(folder.Path());
	for (int32 n = 2; directory.Contains(unique.String()); n++)
		unique.SetToFormat("%s %" B_PRId32, base.String(), n);
	return unique;
}


struct Station {
	BString	path;
	BString	name;
	BString	genre;
	time_t	played;
};


bool
in_trash(const char* path)
{
	BPath trash;
	if (find_directory(B_TRASH_DIRECTORY, &trash) != B_OK)
		return false;
	return strncmp(path, trash.Path(), strlen(trash.Path())) == 0;
}


void
read_station(const BEntry& entry, std::vector<Station>& stations)
{
	BPath path;
	char name[B_FILE_NAME_LENGTH];
	char type[B_MIME_TYPE_LENGTH];
	BNode node(&entry);
	if (entry.GetPath(&path) != B_OK || entry.GetName(name) != B_OK
		|| in_trash(path.Path())
		|| BNodeInfo(&node).GetType(type) != B_OK
		|| strcmp(type, kStationType) != 0)
		return;
	Station station;
	station.path = path.Path();
	station.name = name;
	node.ReadAttrString("Media:Genre", &station.genre);
	station.played = 0;
	node.ReadAttr(kPlayedAttr, B_TIME_TYPE, 0, &station.played,
		sizeof(station.played));
	stations.push_back(station);
}


// Every station on the boot volume, by a query; where there are no
// queries (VitruvianOS), the stations folder's.
void
find_stations(std::vector<Station>& stations)
{
	BVolume volume;
	BVolumeRoster().GetBootVolume(&volume);
	BQuery query;
	query.SetVolume(&volume);
	// By type where the volume indexes it; else by URL, which Haiku
	// indexes, and bookmarks and People files have too (read_station()
	// checks the type)
	index_info index;
	BString predicate("META:url == \"*\"");
	if (fs_stat_index(volume.Device(), "BEOS:TYPE", &index) == 0)
		predicate.SetToFormat("BEOS:TYPE == \"%s\"", kStationType);
	query.SetPredicate(predicate.String());
	if (query.Fetch() == B_OK) {
		BEntry entry;
		while (query.GetNextEntry(&entry) == B_OK)
			read_station(entry, stations);
		return;
	}

	BPath folder;
	if (stations_folder(folder, false) != B_OK)
		return;
	BDirectory directory(folder.Path());
	BEntry entry;
	while (directory.GetNextEntry(&entry, true) == B_OK)
		read_station(entry, stations);
}


BMenuItem*
station_item(const Station& station)
{
	BMessage* message = new BMessage(kMsgPlayStation);
	message->AddString("path", station.path);
	BMenuItem* item = new BMenuItem(station.name.String(), message);
	item->SetTarget(be_app);
	return item;
}

}	// namespace


void
install_station_types()
{
	// The app's own icon for its files
	const void* icon = NULL;
	size_t iconSize = 0;
	app_info info;
	BFile appFile;
	BResources resources;
	if (be_app->GetAppInfo(&info) == B_OK
		&& appFile.SetTo(&info.ref, B_READ_ONLY) == B_OK
		&& resources.SetTo(&appFile) == B_OK)
		icon = resources.LoadResource(B_VECTOR_ICON_TYPE, "BEOS:ICON",
			&iconSize);

	install_type(kStationType, "Radio station", kStationColumns,
		kStationColumnCount, icon, iconSize);
	install_type(kHeardType, "Song heard on the radio", kHeardColumns,
		kHeardColumnCount, icon, iconSize);

	BPath folder;
	if (stations_folder(folder) == B_OK)
		set_tracker_columns(folder.Path(), kStationColumns,
			kStationColumnCount);
	if (heard_folder(folder) == B_OK)
		set_tracker_columns(folder.Path(), kHeardColumns, kHeardColumnCount);

	prune_heard();
}


status_t
stations_folder(BPath& path, bool create)
{
	status_t status = find_directory(B_USER_SETTINGS_DIRECTORY, &path,
		create);
	if (status == B_OK)
		status = path.Append("PowerPlay/Stations");
	if (status == B_OK && create)
		status = create_directory(path.Path(), 0755);
	return status;
}


status_t
heard_folder(BPath& path)
{
	status_t status = find_directory(B_USER_SETTINGS_DIRECTORY, &path, true);
	if (status == B_OK)
		status = path.Append("PowerPlay/Heard");
	if (status == B_OK)
		status = create_directory(path.Path(), 0755);
	return status;
}


status_t
recordings_folder(BPath& path)
{
	status_t status = find_directory(B_USER_DIRECTORY, &path);
	if (status == B_OK)
		status = path.Append("Radio recordings");
	return status;
}


status_t
cache_folder(BPath& path)
{
	status_t status = find_directory(B_USER_CACHE_DIRECTORY, &path, true);
	if (status == B_OK)
		status = path.Append("PowerPlay");
	if (status == B_OK)
		status = create_directory(path.Path(), 0700);
	return status;
}


bool
station_url(const char* path, BString& url)
{
	BNode node(path);
	char type[B_MIME_TYPE_LENGTH];
	if (node.InitCheck() != B_OK || BNodeInfo(&node).GetType(type) != B_OK
		|| (strcmp(type, kStationType) != 0
			&& strcasecmp(type, kBookmarkType) != 0))
		return false;
	if (node.ReadAttrString("META:url", &url) == B_OK && !url.IsEmpty())
		return true;
	// The attribute lost on the way (a zip, a FAT stick): the text
	BFile file(path, B_READ_ONLY);
	char text[2048];
	ssize_t size = file.Read(text, sizeof(text) - 1);
	if (size <= 0)
		return false;
	text[size] = '\0';
	url = text;
	int32 end = url.FindFirst('\n');
	if (end >= 0)
		url.Truncate(end);
	url.Trim();
	return !url.IsEmpty();
}


status_t
save_station(const BPath& folder, const char* name, const char* url,
	const char* genre, const char* bitrate, BPath* saved, bool replace)
{
	BString unique = replace ? BString(name) : unique_name(folder, name);
	BPath path(folder.Path(), unique.String());
	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE
		| (replace ? B_ERASE_FILE : B_FAIL_IF_EXISTS));
	status_t status = file.InitCheck();
	if (status != B_OK)
		return status;
	BString text(url);
	text << "\n";
	file.Write(text.String(), text.Length());
	write_string(file, "META:url", url);
	if (genre != NULL && genre[0] != '\0')
		write_string(file, "Media:Genre", genre);
	if (bitrate != NULL && bitrate[0] != '\0')
		write_string(file, "Audio:Bitrate", bitrate);
	BNodeInfo(&file).SetType(kStationType);
	if (saved != NULL)
		*saved = path;
	return B_OK;
}


void
station_played(const char* path, const char* genre, const char* bitrate)
{
	BNode node(path);
	if (node.InitCheck() != B_OK)
		return;
	time_t now = time(NULL);
	node.WriteAttr(kPlayedAttr, B_TIME_TYPE, 0, &now, sizeof(now));
	BString old;
	if (genre != NULL && genre[0] != '\0'
		&& (node.ReadAttrString("Media:Genre", &old) != B_OK || old.IsEmpty()))
		write_string(node, "Media:Genre", genre);
	if (bitrate != NULL && bitrate[0] != '\0'
		&& (node.ReadAttrString("Audio:Bitrate", &old) != B_OK
			|| old.IsEmpty()))
		write_string(node, "Audio:Bitrate", bitrate);
}


void
station_now_playing(const char* path, const char* stationName,
	const char* title)
{
	std::string artist, song;
	audio::SplitStreamTitle(title, artist, song);
	if (path != NULL && path[0] != '\0') {
		BNode node(path);
		if (node.InitCheck() == B_OK) {
			write_string(node, "Audio:Artist", artist.c_str());
			write_string(node, "Media:Title", song.c_str());
		}
	}

	// The log: one file per song, named by when
	BPath folder;
	if (heard_folder(folder) != B_OK)
		return;
	time_t now = time(NULL);
	char stamp[32];
	strftime(stamp, sizeof(stamp), "%Y-%m-%d %H.%M.%S", localtime(&now));
	BString name(stamp);
	name << " " << title;
	name = unique_name(folder, name.String());
	BFile file(BPath(folder.Path(), name.String()).Path(),
		B_WRITE_ONLY | B_CREATE_FILE | B_FAIL_IF_EXISTS);
	if (file.InitCheck() != B_OK)
		return;
	write_string(file, "Audio:Artist", artist.c_str());
	write_string(file, "Media:Title", song.c_str());
	write_string(file, kStationAttr, stationName);
	file.WriteAttr(kPlayedAttr, B_TIME_TYPE, 0, &now, sizeof(now));
	BNodeInfo(&file).SetType(kHeardType);
}


void
fill_radio_menu(BMenu* menu, bool canSave, bool live, bool recording)
{
	menu->RemoveItems(0, menu->CountItems(), true);
	menu->AddItem(new BMenuItem("Open URL" B_UTF8_ELLIPSIS,
		new BMessage(kMsgOpenUrl), 'U'));
	BMenuItem* item = new BMenuItem("Save as station",
		new BMessage(kMsgSaveStation));
	item->SetEnabled(canSave);
	menu->AddItem(item);
	menu->AddItem(new BMenuItem("Show stations",
		new BMessage(kMsgShowStations)));
#ifndef APP_VOS
	item = new BMenuItem("Record stream", new BMessage(kMsgToggleRecord));
	item->SetMarked(recording);
	item->SetEnabled(live || recording);
	menu->AddItem(item);
	menu->AddItem(new BMenuItem("Get SomaFM channels",
		new BMessage(kMsgGetSomaFM)));
#endif
	menu->SetTargetForItems(be_app);

	std::vector<Station> stations;
	find_stations(stations);
	if (stations.empty())
		return;

	menu->AddSeparatorItem();
	std::vector<Station> recent;
	for (const Station& station : stations)
		if (station.played > 0)
			recent.push_back(station);
	std::sort(recent.begin(), recent.end(),
		[](const Station& a, const Station& b) {
			return a.played > b.played;
		});
	if ((int32)recent.size() > kRecentStations)
		recent.resize(kRecentStations);
	if (!recent.empty()) {
		BMenu* submenu = new BMenu("Recently played");
		for (const Station& station : recent)
			submenu->AddItem(station_item(station));
		menu->AddItem(submenu);
	}

	std::map<BString, std::vector<Station>> byGenre;
	for (const Station& station : stations)
		byGenre[station.genre].push_back(station);
	// Each genre a submenu, those without one ("Other") last; with no
	// genres at all, simply listed
	auto addGenre = [menu, &byGenre](const BString& genre) {
		std::vector<Station>& list = byGenre[genre];
		std::sort(list.begin(), list.end(),
			[](const Station& a, const Station& b) {
				return a.name.ICompare(b.name) < 0;
			});
		BMenu* target = menu;
		if (byGenre.size() > 1) {
			target = new BMenu(genre.IsEmpty() ? "Other" : genre.String());
			menu->AddItem(target);
		}
		for (const Station& station : list)
			target->AddItem(station_item(station));
	};
	for (const auto& entry : byGenre)
		if (!entry.first.IsEmpty())
			addGenre(entry.first);
	if (byGenre.count("") != 0)
		addGenre("");
}


#ifndef APP_VOS

static const char* kSomaFMList = "https://api.somafm.com/channels.json";


static status_t
somafm_thread(void*)
{
	BMessage done(kMsgSomaFMDone);
	int32 count = 0;
	// The list, fetched where only this user writes (each fetch its own)
	BPath json;
	BString name;
	name.SetToFormat("somafm-%" B_PRId32 ".json", find_thread(NULL));
	status_t status = cache_folder(json);
	if (status == B_OK)
		status = json.Append(name.String());
	HttpStream request(kSomaFMList);
	if (status == B_OK)
		status = request.Download(json.Path());

	BMessage channels;
	if (status == B_OK) {
		BFile file(json.Path(), B_READ_ONLY);
		off_t size = 0;
		file.GetSize(&size);
		BString text;
		if (size > 0 && size < 4 * 1024 * 1024) {
			file.Read(text.LockBuffer(size + 1), size);
			text.UnlockBuffer(size);
		}
		// BJson takes tabs between tokens for bad data, and SomaFM indents
		// with them (in a string, a tab would be written \t)
		text.ReplaceAll('\t', ' ');
		status = BPrivate::BJson::Parse(text.String(), channels);
	}
	BEntry(json.Path()).Remove();

	BPath folder;
	if (status == B_OK && (status = stations_folder(folder)) == B_OK
		&& (status = folder.Append("SomaFM")) == B_OK)
		status = create_directory(folder.Path(), 0755);
	BMessage list;
	if (status == B_OK && channels.FindMessage("channels", &list) != B_OK)
		status = B_BAD_DATA;
	if (status == B_OK)
		set_tracker_columns(folder.Path(), kStationColumns,
			kStationColumnCount);

	// An array is a message whose fields are named "0", "1"...
	BMessage channel;
	for (int32 i = 0; status == B_OK; i++) {
		BString index;
		index << i;
		if (list.FindMessage(index.String(), &channel) != B_OK)
			break;
		BString id = channel.GetString("id", "");
		BString title = channel.GetString("title", "");
		if (id.IsEmpty() || title.IsEmpty())
			continue;
		// "ambient|electronic": the first, as a word
		BString genre = channel.GetString("genre", "");
		int32 bar = genre.FindFirst('|');
		if (bar >= 0)
			genre.Truncate(bar);
		genre.Capitalize();
		BString url;
		url.SetToFormat("https://ice1.somafm.com/%s-128-mp3", id.String());
		BString name("SomaFM ");
		name << title;
		name.ReplaceAll('/', '-');

		BFile file(BPath(folder.Path(), name.String()).Path(),
			B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
		if (file.InitCheck() != B_OK)
			continue;
		BString text(url);
		text << "\n";
		file.Write(text.String(), text.Length());
		write_string(file, "META:url", url.String());
		write_string(file, "Media:Genre", genre.String());
		write_string(file, "Audio:Bitrate", "128 kbit/s");
		write_string(file, "PowerPlay:about",
			channel.GetString("description", ""));
		BNodeInfo(&file).SetType(kStationType);
		count++;
	}

	done.AddInt32("count", count);
	done.AddInt32("error", status);
	be_app->PostMessage(&done);
	return B_OK;
}


void
fetch_somafm_channels()
{
	thread_id thread = spawn_thread(somafm_thread, "PowerPlay SomaFM",
		B_NORMAL_PRIORITY, NULL);
	if (thread >= 0)
		resume_thread(thread);
}

#endif	// !APP_VOS


bool
url_from_drop(const BMessage* message, BString& url)
{
	const char* text;
	ssize_t size;
	if (message->FindString("be:url", &text) == B_OK)
		url = text;
	else if (message->FindData("text/plain", B_MIME_TYPE,
			(const void**)&text, &size) == B_OK)
		url.SetTo(text, size);
	else
		return false;
	url.Trim();
	int32 end = url.FindFirst('\n');
	if (end >= 0)
		url.Truncate(end);
	return url.FindFirst("://") > 0 && url.FindFirst(' ') < 0;
}
