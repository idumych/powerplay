/*
 * PowerPlay — ICY metadata: what radio stations put in their audio.
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#include "Icy.h"

#include <algorithm>

namespace audio {


IcyDeframer::IcyDeframer(size_t interval)
	:
	fInterval(interval),
	fUntilMeta(interval),
	fMetaLeft(-1)
{
}


void
IcyDeframer::Feed(const uint8_t* data, size_t size, std::string& audio,
	std::vector<std::string>& titles)
{
	size_t i = 0;
	while (i < size) {
		if (fUntilMeta > 0) {
			size_t count = std::min(size - i, fUntilMeta);
			audio.append((const char*)data + i, count);
			i += count;
			fUntilMeta -= count;
			continue;
		}
		if (fMetaLeft < 0) {
			fMetaLeft = long(data[i++]) * 16;
			fMeta.clear();
		} else {
			size_t count = std::min(size - i, size_t(fMetaLeft));
			fMeta.append((const char*)data + i, count);
			i += count;
			fMetaLeft -= count;
		}
		if (fMetaLeft == 0) {
			std::string title;
			if (StreamTitle(fMeta, title))
				titles.push_back(title);
			fMetaLeft = -1;
			fUntilMeta = fInterval;
		}
	}
}


bool
StreamTitle(const std::string& metadata, std::string& title)
{
	static const std::string kKey = "StreamTitle='";
	size_t start = metadata.find(kKey);
	if (start == std::string::npos)
		return false;
	start += kKey.size();
	size_t end = metadata.find("';", start);
	if (end == std::string::npos) {
		// Unterminated: up to the padding, less its closing quote
		end = std::min(metadata.find('\0', start), metadata.size());
		if (end > start && metadata[end - 1] == '\'')
			end--;
	}
	title = metadata.substr(start, end - start);
	return true;
}


void
SplitStreamTitle(const std::string& title, std::string& artist,
	std::string& song)
{
	size_t dash = title.find(" - ");
	if (dash != std::string::npos && dash > 0) {
		artist = title.substr(0, dash);
		song = title.substr(dash + 3);
	} else {
		artist.clear();
		song = title;
	}
}

}	// namespace audio
