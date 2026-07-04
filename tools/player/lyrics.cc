#include "lyrics.h"

#include <algorithm>

namespace player {

LyricsLog::LyricsLog(std::vector<std::vector<LyricLine>> track_lyrics)
    : track_lyrics_(std::move(track_lyrics)) {
  for (auto &lines : track_lyrics_) {
    std::stable_sort(lines.begin(), lines.end(),
                     [](const LyricLine &a, const LyricLine &b) {
                       return a.seconds < b.seconds;
                     });
  }
}

std::vector<LyricLine> LyricsLog::update(int track, float position) {
  if (track < 0 || track >= static_cast<int>(track_lyrics_.size()))
    return {};
  const auto &lines = track_lyrics_[track];

  bool reset = track != track_ || position < last_position_;
  track_ = track;
  last_position_ = position;

  if (reset) {
    // Jumped backward or changed track: lines strictly before the new
    // position count as already emitted, without logging them.
    emitted_ =
        static_cast<int>(std::lower_bound(lines.begin(), lines.end(), position,
                                          [](const LyricLine &l, float p) {
                                            return l.seconds < p;
                                          }) -
                         lines.begin());
    return {};
  }

  int passed =
      static_cast<int>(std::upper_bound(lines.begin(), lines.end(), position,
                                        [](float p, const LyricLine &l) {
                                          return p < l.seconds;
                                        }) -
                       lines.begin());
  if (passed <= emitted_)
    return {};
  std::vector<LyricLine> crossed(lines.begin() + emitted_,
                                 lines.begin() + passed);
  emitted_ = passed;
  return crossed;
}

bool LyricsLog::any_lyrics() const {
  for (const auto &lines : track_lyrics_) {
    if (!lines.empty())
      return true;
  }
  return false;
}

} // namespace player
