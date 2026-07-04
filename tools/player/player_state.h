#ifndef TOOLS_PLAYER_PLAYER_STATE_H_
#define TOOLS_PLAYER_PLAYER_STATE_H_

#include <variant>
#include <vector>

namespace player {

enum class Action {
  SeekForward,
  SeekBackward,
  SkipForward,
  SkipBackward,
  TogglePause,
  Quit
};

struct LoadTrack {
  int track_index;
  float seek_to_seconds;
};
struct SeekTo {
  float seconds;
};
struct Start {};
struct Stop {};
struct Finished {};

using Effect = std::variant<LoadTrack, SeekTo, Start, Stop, Finished>;

class PlayerState {
public:
  PlayerState(std::vector<float> track_lengths, float seek_delta_sec,
              int start_track = 0);

  std::vector<Effect> start();
  std::vector<Effect> process(std::vector<Action> actions);
  std::vector<Effect> tick(float audio_cursor, bool at_end,
                           bool audio_caught_up);

  int current_track() const;
  float position() const;
  float track_length() const;
  int num_tracks() const;
  bool paused() const;
  bool finished() const;
  bool quit() const;

private:
  std::vector<Effect> resolve_seek(int track, float seconds);

  std::vector<float> track_lengths_;
  float seek_delta_;
  int current_track_ = 0;
  float position_ = 0.0f;
  bool paused_ = false;
  bool seeking_ = false;
  bool finished_ = false;
  bool quit_ = false;
};

} // namespace player

#endif // TOOLS_PLAYER_PLAYER_STATE_H_
