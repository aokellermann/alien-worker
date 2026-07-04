#include "media_remote.h"

#import <Foundation/Foundation.h>
#import <MediaPlayer/MediaPlayer.h>

#include <CoreFoundation/CoreFoundation.h>
#include <unistd.h>

#include <cmath>
#include <mutex>
#include <utility>

namespace player {

namespace {

// Position drift beyond which the published elapsed time is refreshed (i.e. a
// seek happened); smaller drift is extrapolated by the system from the
// published playback rate.
constexpr float kPositionToleranceSec = 0.75f;

} // namespace

struct MediaRemote::Impl {
  std::mutex mutex;
  std::vector<Action> pending;
  bool paused = false;

  // Snapshot last pushed to MPNowPlayingInfoCenter, used to skip redundant
  // updates.
  bool published = false;
  std::string published_title;
  float published_duration = 0.0f;
  float published_position = 0.0f;
  bool published_paused = false;
  double published_at = 0.0;

  std::vector<std::pair<MPRemoteCommand *, id>> targets;
};

MediaRemote::MediaRemote() : impl_(new Impl) {
  @autoreleasepool {
    Impl *impl = impl_;
    MPRemoteCommandCenter *center = [MPRemoteCommandCenter sharedCommandCenter];

    auto track = [impl](MPRemoteCommand *command, id target) {
      impl->targets.push_back({command, target});
    };

    // AirPod stem: single click.
    track(center.togglePlayPauseCommand,
          [center.togglePlayPauseCommand
              addTargetWithHandler:^MPRemoteCommandHandlerStatus(
                  MPRemoteCommandEvent *event) {
                std::lock_guard<std::mutex> lock(impl->mutex);
                impl->pending.push_back(Action::TogglePause);
                return MPRemoteCommandHandlerStatusSuccess;
              }]);

    // Explicit play/pause (Siri, Control Center) only toggle when they would
    // change state, so a stray "play" while playing is not a pause.
    track(
        center.playCommand,
        [center.playCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(
                                MPRemoteCommandEvent *event) {
          std::lock_guard<std::mutex> lock(impl->mutex);
          if (impl->paused)
            impl->pending.push_back(Action::TogglePause);
          return MPRemoteCommandHandlerStatusSuccess;
        }]);

    track(
        center.pauseCommand,
        [center.pauseCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(
                                 MPRemoteCommandEvent *event) {
          std::lock_guard<std::mutex> lock(impl->mutex);
          if (!impl->paused)
            impl->pending.push_back(Action::TogglePause);
          return MPRemoteCommandHandlerStatusSuccess;
        }]);

    // AirPod stem: double click.
    track(center.nextTrackCommand,
          [center.nextTrackCommand
              addTargetWithHandler:^MPRemoteCommandHandlerStatus(
                  MPRemoteCommandEvent *event) {
                std::lock_guard<std::mutex> lock(impl->mutex);
                impl->pending.push_back(Action::SkipForward);
                return MPRemoteCommandHandlerStatusSuccess;
              }]);

    // AirPod stem: triple click.
    track(center.previousTrackCommand,
          [center.previousTrackCommand
              addTargetWithHandler:^MPRemoteCommandHandlerStatus(
                  MPRemoteCommandEvent *event) {
                std::lock_guard<std::mutex> lock(impl->mutex);
                impl->pending.push_back(Action::SkipBackward);
                return MPRemoteCommandHandlerStatusSuccess;
              }]);

    // Disable commands with no handler so Control Center does not render dead
    // controls (e.g. an inert scrubber).
    center.changePlaybackPositionCommand.enabled = NO;
    center.skipForwardCommand.enabled = NO;
    center.skipBackwardCommand.enabled = NO;
    center.seekForwardCommand.enabled = NO;
    center.seekBackwardCommand.enabled = NO;
    center.changeRepeatModeCommand.enabled = NO;
    center.changeShuffleModeCommand.enabled = NO;
    center.ratingCommand.enabled = NO;
    center.likeCommand.enabled = NO;
    center.dislikeCommand.enabled = NO;
    center.bookmarkCommand.enabled = NO;
  }
}

MediaRemote::~MediaRemote() {
  @autoreleasepool {
    for (auto &[command, target] : impl_->targets)
      [command removeTarget:target];
    MPNowPlayingInfoCenter *info_center =
        [MPNowPlayingInfoCenter defaultCenter];
    info_center.nowPlayingInfo = nil;
    info_center.playbackState = MPNowPlayingPlaybackStateStopped;
  }
  delete impl_;
}

std::vector<Action> MediaRemote::poll_actions() {
  std::lock_guard<std::mutex> lock(impl_->mutex);
  return std::exchange(impl_->pending, {});
}

void MediaRemote::update_now_playing(const std::string &title,
                                     float duration_seconds,
                                     float position_seconds, bool paused) {
  @autoreleasepool {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->paused = paused;

    double now = CFAbsoluteTimeGetCurrent();
    bool push = !impl_->published || paused != impl_->published_paused ||
                duration_seconds != impl_->published_duration ||
                title != impl_->published_title;
    if (!push) {
      double expected =
          impl_->published_position +
          (impl_->published_paused ? 0.0 : now - impl_->published_at);
      push = std::fabs(position_seconds - expected) > kPositionToleranceSec;
    }
    if (!push)
      return;

    NSMutableDictionary *info = [NSMutableDictionary dictionary];
    info[MPMediaItemPropertyTitle] =
        [NSString stringWithUTF8String:title.c_str()];
    info[MPMediaItemPropertyPlaybackDuration] = @(duration_seconds);
    info[MPNowPlayingInfoPropertyElapsedPlaybackTime] = @(position_seconds);
    info[MPNowPlayingInfoPropertyPlaybackRate] = paused ? @0.0 : @1.0;
    info[MPNowPlayingInfoPropertyDefaultPlaybackRate] = @1.0;

    MPNowPlayingInfoCenter *info_center =
        [MPNowPlayingInfoCenter defaultCenter];
    info_center.nowPlayingInfo = info;
    info_center.playbackState = paused ? MPNowPlayingPlaybackStatePaused
                                       : MPNowPlayingPlaybackStatePlaying;

    impl_->published = true;
    impl_->published_title = title;
    impl_->published_duration = duration_seconds;
    impl_->published_position = position_seconds;
    impl_->published_paused = paused;
    impl_->published_at = now;
  }
}

void MediaRemote::pump(double seconds) {
  @autoreleasepool {
    // Handles pending media-remote callbacks while sleeping. Falls back to
    // usleep when the run loop has nothing attached and returns immediately.
    SInt32 result = CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, false);
    if (result == kCFRunLoopRunFinished || result == kCFRunLoopRunStopped)
      usleep(static_cast<useconds_t>(seconds * 1e6));
  }
}

} // namespace player
