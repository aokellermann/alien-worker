#include "player_state.h"

namespace player {

PlayerState::PlayerState(std::vector<float> track_lengths, float seek_delta_sec,
                         int start_track)
    : track_lengths_(std::move(track_lengths)), seek_delta_(seek_delta_sec) {
  if (start_track > 0 &&
      start_track < static_cast<int>(track_lengths_.size())) {
    current_track_ = start_track;
  }
}

std::vector<Effect> PlayerState::start() {
  return {LoadTrack{current_track_, 0.0f}, Start{}};
}

std::vector<Effect> PlayerState::process(std::vector<Action> actions) {
  if (finished_ || actions.empty())
    return {};

  int seek_steps = 0;
  int toggle_count = 0;
  bool do_quit = false;
  bool do_skip_forward = false;
  bool do_skip_backward = false;

  for (auto action : actions) {
    switch (action) {
    case Action::SeekForward:
      seek_steps++;
      break;
    case Action::SeekBackward:
      seek_steps--;
      break;
    case Action::SkipForward:
      do_skip_forward = true;
      break;
    case Action::SkipBackward:
      do_skip_backward = true;
      break;
    case Action::TogglePause:
      toggle_count++;
      break;
    case Action::Quit:
      do_quit = true;
      break;
    }
  }

  if (do_quit) {
    finished_ = true;
    quit_ = true;
    return {Finished{}};
  }

  if (do_skip_forward) {
    if (current_track_ >= static_cast<int>(track_lengths_.size()) - 1) {
      finished_ = true;
      return {Stop{}, Finished{}};
    }
    current_track_++;
    position_ = 0.0f;
    seeking_ = false;
    std::vector<Effect> effects = {Stop{}, LoadTrack{current_track_, 0.0f}};
    if (!paused_)
      effects.push_back(Start{});
    return effects;
  }

  if (do_skip_backward) {
    if (current_track_ > 0)
      current_track_--;
    position_ = 0.0f;
    seeking_ = false;
    std::vector<Effect> effects = {Stop{}, LoadTrack{current_track_, 0.0f}};
    if (!paused_)
      effects.push_back(Start{});
    return effects;
  }

  if (toggle_count % 2 != 0) {
    paused_ = !paused_;
    if (paused_)
      return {Stop{}};
    return {Start{}};
  }

  if (seek_steps != 0) {
    float target = position_ + seek_steps * seek_delta_;
    return resolve_seek(current_track_, target);
  }

  return {};
}

std::vector<Effect> PlayerState::resolve_seek(int track, float seconds) {
  int original_track = current_track_;

  while (track < static_cast<int>(track_lengths_.size()) &&
         seconds >= track_lengths_[track]) {
    seconds -= track_lengths_[track];
    track++;
  }

  if (track >= static_cast<int>(track_lengths_.size())) {
    finished_ = true;
    return {Stop{}, Finished{}};
  }

  while (seconds < 0) {
    if (track <= 0) {
      seconds = 0;
      break;
    }
    track--;
    seconds += track_lengths_[track];
  }

  position_ = seconds;
  current_track_ = track;
  seeking_ = true;

  if (track != original_track) {
    std::vector<Effect> effects = {Stop{}, LoadTrack{track, seconds}};
    if (!paused_)
      effects.push_back(Start{});
    return effects;
  } else {
    std::vector<Effect> effects = {Stop{}, SeekTo{seconds}};
    if (!paused_)
      effects.push_back(Start{});
    return effects;
  }
}

std::vector<Effect> PlayerState::tick(float audio_cursor, bool at_end,
                                      bool audio_caught_up) {
  if (finished_)
    return {};

  if (seeking_ && audio_caught_up) {
    seeking_ = false;
  }
  if (!seeking_) {
    position_ = audio_cursor;
  }

  if (at_end && !seeking_) {
    if (current_track_ >= static_cast<int>(track_lengths_.size()) - 1) {
      finished_ = true;
      return {Finished{}};
    }
    current_track_++;
    position_ = 0.0f;
    paused_ = false;
    return {LoadTrack{current_track_, 0.0f}, Start{}};
  }

  return {};
}

int PlayerState::current_track() const { return current_track_; }
float PlayerState::position() const { return position_; }
float PlayerState::track_length() const {
  return track_lengths_[current_track_];
}
int PlayerState::num_tracks() const {
  return static_cast<int>(track_lengths_.size());
}
bool PlayerState::paused() const { return paused_; }
bool PlayerState::finished() const { return finished_; }
bool PlayerState::quit() const { return quit_; }

} // namespace player
