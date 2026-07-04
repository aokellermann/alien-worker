#include "metadata.h"

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace player {
namespace {

void push_be32(std::vector<uint8_t> &out, uint32_t value) {
  out.push_back(static_cast<uint8_t>(value >> 24));
  out.push_back(static_cast<uint8_t>(value >> 16));
  out.push_back(static_cast<uint8_t>(value >> 8));
  out.push_back(static_cast<uint8_t>(value));
}

// Builds a SYLT frame body for the single-byte encodings (ISO-8859-1/UTF-8).
std::vector<uint8_t>
make_sylt(uint8_t encoding, uint8_t timestamp_format,
          const std::vector<std::pair<std::string, uint32_t>> &entries,
          const std::string &descriptor = "") {
  std::vector<uint8_t> body = {encoding, 'e', 'n', 'g', timestamp_format, 0x01};
  for (char c : descriptor)
    body.push_back(static_cast<uint8_t>(c));
  body.push_back(0);
  for (const auto &[text, ms] : entries) {
    for (char c : text)
      body.push_back(static_cast<uint8_t>(c));
    body.push_back(0);
    push_be32(body, ms);
  }
  return body;
}

TEST(ParseSyltFrame, BasicEntriesMillisecondsToSeconds) {
  auto body = make_sylt(0x00, 2, {{"one", 1000}, {"two", 2500}});
  auto lines = parse_sylt_frame(body.data(), body.size());
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_FLOAT_EQ(lines[0].seconds, 1.0f);
  EXPECT_EQ(lines[0].text, "one");
  EXPECT_FLOAT_EQ(lines[1].seconds, 2.5f);
  EXPECT_EQ(lines[1].text, "two");
}

TEST(ParseSyltFrame, StripsSurroundingNewlines) {
  auto body = make_sylt(0x00, 2, {{"hello\n", 500}, {"\nworld\r\n", 1500}});
  auto lines = parse_sylt_frame(body.data(), body.size());
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_EQ(lines[0].text, "hello");
  EXPECT_EQ(lines[1].text, "world");
}

TEST(ParseSyltFrame, SkipsNonEmptyDescriptor) {
  auto body = make_sylt(0x00, 2, {{"line", 1000}}, "captions");
  auto lines = parse_sylt_frame(body.data(), body.size());
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_EQ(lines[0].text, "line");
}

TEST(ParseSyltFrame, Utf8Encoding) {
  auto body = make_sylt(0x03, 2, {{"caf\xC3\xA9", 1000}});
  auto lines = parse_sylt_frame(body.data(), body.size());
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_EQ(lines[0].text, "caf\xC3\xA9");
}

TEST(ParseSyltFrame, Utf16WithByteOrderMark) {
  std::vector<uint8_t> body = {0x01, 'e', 'n', 'g', 2, 0x01};
  body.insert(body.end(), {0x00, 0x00}); // empty descriptor
  body.insert(body.end(),
              {0xFF, 0xFE, 'h', 0x00, 'i', 0x00, 0x00, 0x00}); // "hi" LE
  push_be32(body, 1500);
  auto lines = parse_sylt_frame(body.data(), body.size());
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_FLOAT_EQ(lines[0].seconds, 1.5f);
  EXPECT_EQ(lines[0].text, "hi");
}

TEST(ParseSyltFrame, Utf16BigEndianWithoutByteOrderMark) {
  std::vector<uint8_t> body = {0x02, 'e', 'n', 'g', 2, 0x01};
  body.insert(body.end(), {0x00, 0x00}); // empty descriptor
  body.insert(body.end(), {0x00, 'h', 0x00, 'i', 0x00, 0x00});
  push_be32(body, 2000);
  auto lines = parse_sylt_frame(body.data(), body.size());
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_EQ(lines[0].text, "hi");
}

TEST(ParseSyltFrame, MpegFrameTimestampsUnsupported) {
  auto body = make_sylt(0x00, 1, {{"line", 1000}});
  EXPECT_TRUE(parse_sylt_frame(body.data(), body.size()).empty());
}

TEST(ParseSyltFrame, TruncatedPayloadReturnsParsedPrefix) {
  auto body = make_sylt(0x00, 2, {{"one", 1000}, {"two", 2500}});
  auto lines = parse_sylt_frame(body.data(), body.size() - 2);
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_EQ(lines[0].text, "one");
}

TEST(ParseSyltFrame, TooShortBodyReturnsEmpty) {
  std::vector<uint8_t> body = {0x00, 'e', 'n', 'g'};
  EXPECT_TRUE(parse_sylt_frame(body.data(), body.size()).empty());
  EXPECT_TRUE(parse_sylt_frame(body.data(), 0).empty());
}

TEST(ParseSyltFrame, UnsortedEntriesComeBackSorted) {
  auto body = make_sylt(0x00, 2, {{"late", 5000}, {"early", 1000}});
  auto lines = parse_sylt_frame(body.data(), body.size());
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_EQ(lines[0].text, "early");
  EXPECT_EQ(lines[1].text, "late");
}

// --- File-level reading ---

// Builds a minimal ID3v2.3-tagged file containing the given frames.
std::vector<uint8_t> make_id3v23_file(
    const std::vector<std::pair<std::string, std::vector<uint8_t>>> &frames) {
  std::vector<uint8_t> tag;
  for (const auto &[id, payload] : frames) {
    for (char c : id)
      tag.push_back(static_cast<uint8_t>(c));
    push_be32(tag, static_cast<uint32_t>(payload.size()));
    tag.push_back(0); // frame flags
    tag.push_back(0);
    tag.insert(tag.end(), payload.begin(), payload.end());
  }
  std::vector<uint8_t> file = {'I', 'D', '3', 3, 0, 0};
  uint32_t size = static_cast<uint32_t>(tag.size());
  file.push_back((size >> 21) & 0x7F);
  file.push_back((size >> 14) & 0x7F);
  file.push_back((size >> 7) & 0x7F);
  file.push_back(size & 0x7F);
  file.insert(file.end(), tag.begin(), tag.end());
  return file;
}

std::string write_temp_file(const std::string &name,
                            const std::vector<uint8_t> &bytes) {
  const char *tmpdir = getenv("TEST_TMPDIR");
  std::string path = std::string(tmpdir ? tmpdir : "/tmp") + "/" + name;
  FILE *f = fopen(path.c_str(), "wb");
  EXPECT_NE(f, nullptr);
  fwrite(bytes.data(), 1, bytes.size(), f);
  fclose(f);
  return path;
}

TEST(ReadSyncedLyrics, ReadsSyltFromTaggedFile) {
  auto file = make_id3v23_file(
      {{"TIT2", {0x00, 'S', 'o', 'n', 'g'}},
       {"SYLT", make_sylt(0x00, 2, {{"hello", 1000}, {"world", 2000}})}});
  std::string path = write_temp_file("tagged.mp3", file);

  EXPECT_EQ(read_title(path), "Song");
  auto lines = read_synced_lyrics(path);
  ASSERT_EQ(lines.size(), 2u);
  EXPECT_EQ(lines[0].text, "hello");
  EXPECT_FLOAT_EQ(lines[1].seconds, 2.0f);
}

TEST(ReadSyncedLyrics, EmptyWhenNoSyltFrame) {
  auto file = make_id3v23_file({{"TIT2", {0x00, 'S', 'o', 'n', 'g'}}});
  std::string path = write_temp_file("no_sylt.mp3", file);
  EXPECT_TRUE(read_synced_lyrics(path).empty());
}

TEST(ReadSyncedLyrics, EmptyForMissingFile) {
  EXPECT_TRUE(read_synced_lyrics("/nonexistent/file.mp3").empty());
}

} // namespace
} // namespace player
