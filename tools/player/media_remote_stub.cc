#include "media_remote.h"

#include <unistd.h>

namespace player {

struct MediaRemote::Impl {};

MediaRemote::MediaRemote() : impl_(nullptr) {}

MediaRemote::~MediaRemote() = default;

std::vector<Action> MediaRemote::poll_actions() { return {}; }

void MediaRemote::update_now_playing(const std::string &, float, float, bool) {}

void MediaRemote::pump(double seconds) {
  usleep(static_cast<useconds_t>(seconds * 1e6));
}

} // namespace player
