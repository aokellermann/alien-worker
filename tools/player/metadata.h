#ifndef TOOLS_PLAYER_METADATA_H_
#define TOOLS_PLAYER_METADATA_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "lyrics.h"

namespace player {

// Reads the human-readable title embedded in an audio file's ID3v2 tag and
// returns it as UTF-8. Returns an empty string when the file has no title tag
// or cannot be read.
std::string read_title(const std::string &path);

// Reads the synchronized lyrics (SYLT frame) embedded in an audio file's
// ID3v2 tag. Returns an empty vector when the file has no synchronized
// lyrics or cannot be read.
std::vector<LyricLine> read_synced_lyrics(const std::string &path);

// Decodes a SYLT frame body (exposed for testing). Only millisecond
// timestamps are supported; entries come back sorted by time with
// surrounding newlines stripped.
std::vector<LyricLine> parse_sylt_frame(const uint8_t *data, size_t len);

} // namespace player

#endif // TOOLS_PLAYER_METADATA_H_
