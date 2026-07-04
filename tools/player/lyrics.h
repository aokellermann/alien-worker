#ifndef TOOLS_PLAYER_LYRICS_H_
#define TOOLS_PLAYER_LYRICS_H_

#include <string>
#include <vector>

namespace player {

struct LyricLine {
  float seconds;
  std::string text;
  bool operator==(const LyricLine &) const = default;
};

// Tracks which lyric lines playback has crossed so they can be logged. The
// log is append-only: update() emits each line whose timestamp was newly
// passed. Backward jumps and track changes silently move the cursor to the
// new position, so re-played lines are logged again as they are re-sung and
// entering a track mid-way does not emit its earlier lines.
class LyricsLog {
public:
  // track_lyrics[i] holds track i's lines; each track is sorted by time.
  explicit LyricsLog(std::vector<std::vector<LyricLine>> track_lyrics);

  // Observes a playback position; returns lines newly crossed since the
  // previous call, oldest first.
  std::vector<LyricLine> update(int track, float position);

  bool any_lyrics() const;

private:
  std::vector<std::vector<LyricLine>> track_lyrics_;
  int track_ = 0;
  int emitted_ = 0;
  float last_position_ = 0.0f;
};

} // namespace player

#endif // TOOLS_PLAYER_LYRICS_H_
