/*
 * PowerPlay — ICY metadata: what radio stations put in their audio.
 *
 * Asked for it (Icy-MetaData: 1), a station sends icy-metaint audio bytes,
 * then a length byte and that many 16-byte blocks of text
 * ("StreamTitle='Artist - Song';StreamUrl='';", zero-padded), and again.
 *
 * Portable: no Haiku headers, so the host tests can use it.
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#ifndef POWERPLAY_ICY_H
#define POWERPLAY_ICY_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace audio {

// Takes the metadata out of a station's bytes, however they're split.
class IcyDeframer {
public:
	explicit					IcyDeframer(size_t interval);

			// Appends the audio in data to audio, and the title of each
			// metadata block that has one to titles.
			void				Feed(const uint8_t* data, size_t size,
									std::string& audio,
									std::vector<std::string>& titles);

private:
			size_t				fInterval;
			size_t				fUntilMeta;		// audio bytes before it
			long				fMetaLeft;		// -1: the length byte next
			std::string			fMeta;
};

// The StreamTitle in a metadata block; false if it has none.
bool StreamTitle(const std::string& metadata, std::string& title);

// "Artist - Song" split the way stations send it; all of it is the song
// when there's no " - ".
void SplitStreamTitle(const std::string& title, std::string& artist,
	std::string& song);

}	// namespace audio

#endif	// POWERPLAY_ICY_H
