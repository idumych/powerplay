/*
 * PowerPlay — radio stations as files, as People files are people.
 *
 * A station is a small file of its own type with the stream's URL in
 * META:url (and as its text, should a file system drop the attribute),
 * its genre and bit rate, when it was last played, and what it's playing
 * now (Audio:Artist, Media:Title). Tracker shows and edits them as
 * columns; queries find them. Every song heard is logged the same way, so
 * a query answers "what did I hear on that station?".
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#ifndef POWERPLAY_STATIONS_H
#define POWERPLAY_STATIONS_H

#include <Entry.h>
#include <Path.h>
#include <String.h>

class BMenu;
class BMessage;

extern const char* kStationType;
extern const char* kHeardType;

// The file types and their columns; once at launch.
void		install_station_types();

// Where "Save as station" puts stations
status_t	stations_folder(BPath& path, bool create = true);
// Where each song heard is logged, made if need be
status_t	heard_folder(BPath& path);
// Where Record stream saves (made when recording starts)
status_t	recordings_folder(BPath& path);
// This user's own place for downloads, made if need be
status_t	cache_folder(BPath& path);

// The URL of a station file, or of a Web bookmark; false for anything else.
bool		station_url(const char* path, BString& url);

// A station file named name in folder, with what's known: a new one
// (made unique), or into the one Tracker made for a drag (replace).
status_t	save_station(const BPath& folder, const char* name, const char* url,
				const char* genre, const char* bitrate, BPath* saved = NULL,
				bool replace = false);

// The station was just played: when, and its genre and bit rate if the
// file doesn't say yet.
void		station_played(const char* path, const char* genre,
				const char* bitrate);

// A new "Artist - Title" from the station: on its file, and in the log.
void		station_now_playing(const char* path, const char* stationName,
				const char* title);

// The Radio menu, made anew each time it opens: Open URL, Save as station,
// Show stations, Record, then the stations, recently played and by genre
// (items send kMsgPlayStation with "path"). Every item targets the app.
void		fill_radio_menu(BMenu* menu, bool canSave, bool live,
				bool recording);

// In a thread of its own: SomaFM's channel list, as station files in
// Stations/SomaFM (made again, not doubled, each time). Posts the app
// kMsgSomaFMDone with "count" and "error".
void		fetch_somafm_channels();

// A URL dragged in from a browser or a text view, if the message has one.
bool		url_from_drop(const BMessage* message, BString& url);

#endif	// POWERPLAY_STATIONS_H
