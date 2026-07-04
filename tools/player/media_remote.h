#ifndef TOOLS_PLAYER_MEDIA_REMOTE_H_
#define TOOLS_PLAYER_MEDIA_REMOTE_H_

#include <string>
#include <vector>

#include "player_state.h"

namespace player {

// Routes system media-remote commands (AirPod stem clicks, keyboard media
// keys, Control Center) to player Actions. macOS only delivers those commands
// to the process that publishes Now Playing metadata, so update_now_playing()
// must be called every tick; redundant calls are cheap and skipped internally.
// On non-Apple platforms every method is a no-op except pump(), which sleeps.
class MediaRemote {
public:
  MediaRemote();
  ~MediaRemote();

  MediaRemote(const MediaRemote &) = delete;
  MediaRemote &operator=(const MediaRemote &) = delete;

  // Drains commands received since the last call.
  std::vector<Action> poll_actions();

  // Publishes title, duration, position, and pause state to the system.
  // Pushes only on track/pause changes and position jumps; the system
  // extrapolates position from the published playback rate in between.
  void update_now_playing(const std::string &title, float duration_seconds,
                          float position_seconds, bool paused);

  // Runs the main-thread run loop for up to `seconds`, delivering pending
  // command callbacks. Must be called from the main thread; doubles as the
  // poll-loop sleep.
  void pump(double seconds);

private:
  struct Impl;
  Impl *impl_;
};

} // namespace player

#endif // TOOLS_PLAYER_MEDIA_REMOTE_H_
