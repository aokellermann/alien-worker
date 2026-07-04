#include "metadata.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace player {
namespace {

// Appends the UTF-8 encoding of a Unicode code point to out.
void append_utf8(uint32_t cp, std::string &out) {
  if (cp <= 0x7F) {
    out.push_back(static_cast<char>(cp));
  } else if (cp <= 0x7FF) {
    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp <= 0xFFFF) {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

uint16_t read_u16(const uint8_t *p, bool little_endian) {
  return little_endian ? static_cast<uint16_t>(p[0] | (p[1] << 8))
                       : static_cast<uint16_t>((p[0] << 8) | p[1]);
}

// Decodes text bytes in the given ID3v2 encoding to UTF-8, stopping at the
// first NUL terminator.
std::string decode_segment(uint8_t encoding, const uint8_t *text,
                           size_t text_len) {
  std::string out;

  switch (encoding) {
  case 0x00: // ISO-8859-1: one byte per code point.
    for (size_t i = 0; i < text_len && text[i] != 0; ++i)
      append_utf8(text[i], out);
    break;
  case 0x03: // UTF-8: already in the target encoding.
    for (size_t i = 0; i < text_len && text[i] != 0; ++i)
      out.push_back(static_cast<char>(text[i]));
    break;
  case 0x01:   // UTF-16 with a leading byte-order mark.
  case 0x02: { // UTF-16BE without a byte-order mark.
    bool little_endian = false;
    if (encoding == 0x01 && text_len >= 2) {
      if (text[0] == 0xFF && text[1] == 0xFE)
        little_endian = true;
      text += 2; // consume the byte-order mark
      text_len -= 2;
    }
    for (size_t i = 0; i + 1 < text_len; i += 2) {
      uint16_t unit = read_u16(text + i, little_endian);
      if (unit == 0)
        break;
      uint32_t cp = unit;
      if (unit >= 0xD800 && unit <= 0xDBFF && i + 3 < text_len) {
        uint16_t lo = read_u16(text + i + 2, little_endian);
        if (lo >= 0xDC00 && lo <= 0xDFFF) {
          cp = 0x10000 + (((unit - 0xD800u) << 10) | (lo - 0xDC00u));
          i += 2; // consumed the low surrogate too
        }
      }
      append_utf8(cp, out);
    }
    break;
  }
  default:
    break;
  }
  return out;
}

// Decodes an ID3v2 text-frame body (a leading encoding byte followed by the
// text) to UTF-8, stopping at the first NUL terminator.
std::string decode_text(const uint8_t *data, size_t len) {
  if (len == 0)
    return "";
  return decode_segment(data[0], data + 1, len - 1);
}

// Decodes the NUL-terminated string at pos and advances pos past the
// terminator (two bytes wide for the UTF-16 encodings), or to len when the
// string is unterminated.
std::string read_terminated(const uint8_t *data, size_t len, size_t &pos,
                            uint8_t encoding) {
  size_t start = pos;
  if (encoding == 0x01 || encoding == 0x02) {
    size_t end = start;
    while (end + 1 < len && !(data[end] == 0 && data[end + 1] == 0))
      end += 2;
    std::string out = decode_segment(encoding, data + start, end - start);
    pos = (end + 1 < len) ? end + 2 : len;
    return out;
  }
  size_t end = start;
  while (end < len && data[end] != 0)
    ++end;
  std::string out = decode_segment(encoding, data + start, end - start);
  pos = (end < len) ? end + 1 : len;
  return out;
}

// ID3v2 sizes are stored as "syncsafe" integers: 7 meaningful bits per byte.
uint32_t syncsafe32(const uint8_t *p) {
  return (static_cast<uint32_t>(p[0] & 0x7F) << 21) |
         (static_cast<uint32_t>(p[1] & 0x7F) << 14) |
         (static_cast<uint32_t>(p[2] & 0x7F) << 7) |
         static_cast<uint32_t>(p[3] & 0x7F);
}

uint32_t be32(const uint8_t *p) {
  return (static_cast<uint32_t>(p[0]) << 24) |
         (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

// Reads the ID3v2 tag body from the file and sets pos to the first frame
// (past any extended header). Returns false when there is no readable tag.
bool read_tag(const std::string &path, uint8_t &major,
              std::vector<uint8_t> &body, size_t &pos) {
  FILE *f = fopen(path.c_str(), "rb");
  if (!f)
    return false;

  uint8_t header[10];
  bool got_header = fread(header, 1, sizeof(header), f) == sizeof(header);
  if (!got_header || header[0] != 'I' || header[1] != 'D' || header[2] != '3') {
    fclose(f);
    return false;
  }

  major = header[3];
  uint8_t flags = header[5];
  uint32_t tag_size = syncsafe32(header + 6);

  body.resize(tag_size);
  if (fread(body.data(), 1, tag_size, f) != tag_size) {
    fclose(f);
    return false;
  }
  fclose(f);

  pos = 0;

  // Skip an optional extended header before the frames begin.
  if (flags & 0x40) {
    if (major == 4 && pos + 4 <= body.size())
      pos += syncsafe32(body.data() + pos); // size includes its own 4 bytes
    else if (pos + 4 <= body.size())
      pos += 4 + be32(body.data() + pos); // size excludes the 4-byte field
  }

  return true;
}

// Finds the first frame with the given ID (4 characters for ID3v2.3/2.4,
// 3 characters for ID3v2.2) and returns its payload location in body.
bool find_frame(const std::vector<uint8_t> &body, size_t pos, uint8_t major,
                const char *id4, const char *id3, size_t &payload,
                uint32_t &size) {
  if (major >= 3) {
    // ID3v2.3/2.4: 10-byte frame headers with 4-character IDs.
    while (pos + 10 <= body.size() && body[pos] != 0) {
      const uint8_t *fr = body.data() + pos;
      uint32_t fsize = (major == 4) ? syncsafe32(fr + 4) : be32(fr + 4);
      pos += 10;
      if (fsize == 0 || pos + fsize > body.size())
        break;
      if (memcmp(fr, id4, 4) == 0) {
        payload = pos;
        size = fsize;
        return true;
      }
      pos += fsize;
    }
  } else {
    // ID3v2.2: 6-byte frame headers with 3-character IDs.
    while (pos + 6 <= body.size() && body[pos] != 0) {
      const uint8_t *fr = body.data() + pos;
      uint32_t fsize = (static_cast<uint32_t>(fr[3]) << 16) |
                       (static_cast<uint32_t>(fr[4]) << 8) |
                       static_cast<uint32_t>(fr[5]);
      pos += 6;
      if (fsize == 0 || pos + fsize > body.size())
        break;
      if (memcmp(fr, id3, 3) == 0) {
        payload = pos;
        size = fsize;
        return true;
      }
      pos += fsize;
    }
  }
  return false;
}

} // namespace

std::string read_title(const std::string &path) {
  uint8_t major;
  std::vector<uint8_t> body;
  size_t pos;
  if (!read_tag(path, major, body, pos))
    return "";

  size_t payload;
  uint32_t size;
  if (!find_frame(body, pos, major, "TIT2", "TT2", payload, size))
    return "";
  return decode_text(body.data() + payload, size);
}

std::vector<LyricLine> parse_sylt_frame(const uint8_t *data, size_t len) {
  // Body: encoding, 3-byte language, timestamp format, content type,
  // NUL-terminated descriptor, then [NUL-terminated text, 4-byte timestamp]
  // entries.
  if (len < 6)
    return {};
  uint8_t encoding = data[0];
  uint8_t timestamp_format = data[4];
  if (timestamp_format != 2) // only millisecond timestamps, not MPEG frames
    return {};

  size_t pos = 6;
  read_terminated(data, len, pos, encoding); // skip the content descriptor

  std::vector<LyricLine> lines;
  while (pos < len) {
    std::string text = read_terminated(data, len, pos, encoding);
    if (pos + 4 > len)
      break;
    uint32_t ms = be32(data + pos);
    pos += 4;

    // Writers commonly delimit entries with newlines; strip them.
    size_t b = text.find_first_not_of("\r\n");
    size_t e = text.find_last_not_of("\r\n");
    text = (b == std::string::npos) ? "" : text.substr(b, e - b + 1);

    lines.push_back({ms / 1000.0f, std::move(text)});
  }

  std::stable_sort(lines.begin(), lines.end(),
                   [](const LyricLine &a, const LyricLine &b) {
                     return a.seconds < b.seconds;
                   });
  return lines;
}

std::vector<LyricLine> read_synced_lyrics(const std::string &path) {
  uint8_t major;
  std::vector<uint8_t> body;
  size_t pos;
  if (!read_tag(path, major, body, pos))
    return {};

  size_t payload;
  uint32_t size;
  if (!find_frame(body, pos, major, "SYLT", "SLT", payload, size))
    return {};
  return parse_sylt_frame(body.data() + payload, size);
}

} // namespace player
