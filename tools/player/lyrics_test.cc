#include "lyrics.h"

#include <gtest/gtest.h>

namespace player {
namespace {

std::vector<std::string> texts(const std::vector<LyricLine> &lines) {
  std::vector<std::string> out;
  for (const auto &l : lines)
    out.push_back(l.text);
  return out;
}

class LyricsLogTest : public ::testing::Test {
protected:
  // Track 0: lines at 1s, 2s, 3s. Track 1: no lyrics. Track 2: 0s, 5s.
  LyricsLog log{{{{1.0f, "one"}, {2.0f, "two"}, {3.0f, "three"}},
                 {},
                 {{0.0f, "zero"}, {5.0f, "five"}}}};
};

TEST_F(LyricsLogTest, EmitsNothingBeforeFirstTimestamp) {
  EXPECT_TRUE(log.update(0, 0.5f).empty());
}

TEST_F(LyricsLogTest, EmitsEachLineOnceInOrder) {
  EXPECT_EQ(texts(log.update(0, 1.5f)), (std::vector<std::string>{"one"}));
  EXPECT_TRUE(log.update(0, 1.6f).empty());
  EXPECT_EQ(texts(log.update(0, 3.5f)),
            (std::vector<std::string>{"two", "three"}));
  EXPECT_TRUE(log.update(0, 4.0f).empty());
}

TEST_F(LyricsLogTest, RepeatedSamePositionEmitsNothing) {
  EXPECT_EQ(log.update(0, 2.5f).size(), 2u);
  EXPECT_TRUE(log.update(0, 2.5f).empty());
}

TEST_F(LyricsLogTest, LineAtTimeZeroEmittedOnFirstUpdate) {
  LyricsLog zero_log{{{{0.0f, "zero"}}}};
  EXPECT_EQ(texts(zero_log.update(0, 0.0f)),
            (std::vector<std::string>{"zero"}));
}

TEST_F(LyricsLogTest, ForwardJumpBurstsSkippedLines) {
  EXPECT_EQ(texts(log.update(0, 10.0f)),
            (std::vector<std::string>{"one", "two", "three"}));
}

TEST_F(LyricsLogTest, BackwardJumpEmitsNothingThenReEmits) {
  log.update(0, 3.5f);
  EXPECT_TRUE(log.update(0, 1.5f).empty());
  EXPECT_EQ(texts(log.update(0, 2.5f)), (std::vector<std::string>{"two"}));
}

TEST_F(LyricsLogTest, BackwardJumpOntoExactTimestampReEmitsThatLine) {
  log.update(0, 3.5f);
  EXPECT_TRUE(log.update(0, 2.0f).empty());
  EXPECT_EQ(texts(log.update(0, 2.0f)), (std::vector<std::string>{"two"}));
}

TEST_F(LyricsLogTest, TrackChangeDoesNotBurstPrefix) {
  log.update(0, 1.5f);
  EXPECT_TRUE(log.update(2, 4.0f).empty());
  EXPECT_EQ(texts(log.update(2, 5.5f)), (std::vector<std::string>{"five"}));
}

TEST_F(LyricsLogTest, EnteringTrackAtExactTimestampEmitsCurrentLine) {
  log.update(0, 1.5f);
  EXPECT_TRUE(log.update(2, 5.0f).empty());
  EXPECT_EQ(texts(log.update(2, 5.0f)), (std::vector<std::string>{"five"}));
}

TEST_F(LyricsLogTest, ReturningToEarlierTrackReEmitsFromEntry) {
  log.update(0, 3.5f);
  log.update(2, 6.0f);
  EXPECT_TRUE(log.update(0, 0.0f).empty());
  EXPECT_EQ(texts(log.update(0, 1.5f)), (std::vector<std::string>{"one"}));
}

TEST_F(LyricsLogTest, LyricLessTrackEmitsNothing) {
  EXPECT_TRUE(log.update(1, 100.0f).empty());
}

TEST_F(LyricsLogTest, OutOfRangeTrackEmitsNothing) {
  EXPECT_TRUE(log.update(5, 1.0f).empty());
  EXPECT_TRUE(log.update(-1, 1.0f).empty());
}

TEST_F(LyricsLogTest, UnsortedInputEmitsInTimeOrder) {
  LyricsLog unsorted{{{{3.0f, "three"}, {1.0f, "one"}, {2.0f, "two"}}}};
  EXPECT_EQ(texts(unsorted.update(0, 10.0f)),
            (std::vector<std::string>{"one", "two", "three"}));
}

TEST_F(LyricsLogTest, AnyLyrics) {
  EXPECT_TRUE(log.any_lyrics());
  LyricsLog empty_tracks{{{}, {}}};
  EXPECT_FALSE(empty_tracks.any_lyrics());
  LyricsLog no_tracks{{}};
  EXPECT_FALSE(no_tracks.any_lyrics());
}

} // namespace
} // namespace player
