#include <atomic>
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "display.h"
#include "input.h"
#include "lyrics.h"
#include "media_remote.h"
#include "metadata.h"
#include "player_state.h"

static FILE *logfile = nullptr;

static const char *action_name(player::Action a) {
  switch (a) {
  case player::Action::SeekForward:
    return "SeekForward";
  case player::Action::SeekBackward:
    return "SeekBackward";
  case player::Action::SkipForward:
    return "SkipForward";
  case player::Action::SkipBackward:
    return "SkipBackward";
  case player::Action::TogglePause:
    return "TogglePause";
  case player::Action::Quit:
    return "Quit";
  }
  return "?";
}

static void log_effects(const char *source,
                        const std::vector<player::Effect> &effects) {
  if (!logfile || effects.empty())
    return;
  fprintf(logfile, "  effects from %s:", source);
  for (const auto &e : effects) {
    if (const auto *lt = std::get_if<player::LoadTrack>(&e))
      fprintf(logfile, " LoadTrack{%d, %.6f}", lt->track_index,
              lt->seek_to_seconds);
    else if (const auto *st = std::get_if<player::SeekTo>(&e))
      fprintf(logfile, " SeekTo{%.6f}", st->seconds);
    else if (std::holds_alternative<player::Start>(e))
      fprintf(logfile, " Start");
    else if (std::holds_alternative<player::Stop>(e))
      fprintf(logfile, " Stop");
    else if (std::holds_alternative<player::Finished>(e))
      fprintf(logfile, " Finished");
  }
  fprintf(logfile, "\n");
  fflush(logfile);
}

volatile sig_atomic_t stop_requested = 0;
volatile sig_atomic_t resize_requested = 0;

void signal_handler(int) { stop_requested = 1; }
void resize_handler(int) { resize_requested = 1; }

bool file_exists(const std::string &name) {
  struct stat buffer;
  return stat(name.c_str(), &buffer) == 0;
}

int main(int argc, char *argv[]) {
  if (argc < 2) {
    std::cerr << "Usage: " << argv[0] << " <file1> [file2 ...]" << std::endl;
    return 1;
  }

  // Each argument is an audio file; its title comes from the embedded metadata,
  // falling back to the file path when the file carries no title tag. Synced
  // lyrics come from the same tag; tracks without them get an empty list.
  std::vector<std::pair<std::string, std::string>> playlist;
  std::vector<std::vector<player::LyricLine>> all_lyrics;
  int start_track = 0;
  for (int i = 1; i < argc; ++i) {
    std::string file = argv[i];
    if (file.rfind("--start-from=", 0) == 0) {
      start_track = std::atoi(file.c_str() + std::string("--start-from=").size());
      continue;
    }
    if (!file_exists(file)) {
      std::cerr << "Warning: File not found: " << file << std::endl;
      continue;
    }
    std::string title = player::read_title(file);
    playlist.push_back({title.empty() ? file : title, file});
    all_lyrics.push_back(player::read_synced_lyrics(file));
  }

  if (playlist.empty()) {
    std::cerr << "Error: No valid audio files found." << std::endl;
    return 1;
  }

  ma_engine engine;
  if (ma_engine_init(nullptr, &engine) != MA_SUCCESS) {
    std::cerr << "Error: Failed to initialize audio engine." << std::endl;
    return 1;
  }

  // Pre-scan track lengths (metadata only, fast)
  std::vector<float> track_lengths;
  for (const auto &[title, file] : playlist) {
    ma_sound probe;
    if (ma_sound_init_from_file(&engine, file.c_str(), 0, nullptr, nullptr,
                                &probe) != MA_SUCCESS) {
      track_lengths.push_back(0.0f);
      continue;
    }
    float len = 0;
    ma_sound_get_length_in_seconds(&probe, &len);
    track_lengths.push_back(len);
    ma_sound_uninit(&probe);
  }

  // Cache holders: one decoded sound per track kept alive so the resource
  // manager never evicts the PCM data. This makes reinits instant.
  // Per-track atomic states: 0=none, 1=loading, 2=ready.
  // Threads only block when competing for the same track.
  std::vector<ma_sound> cache(playlist.size());
  auto cache_state = std::make_unique<std::atomic<int>[]>(playlist.size());
  for (size_t i = 0; i < playlist.size(); ++i)
    cache_state[i] = 0;
  std::mutex cache_cv_mutex;
  std::condition_variable cache_cv;

  auto ensure_cached = [&](int track) {
    int expected = 0;
    if (cache_state[track].compare_exchange_strong(expected, 1)) {
      // We claimed it — decode now.
      if (ma_sound_init_from_file(&engine, playlist[track].second.c_str(),
                                  MA_SOUND_FLAG_DECODE, nullptr, nullptr,
                                  &cache[track]) == MA_SUCCESS) {
        cache_state[track] = 2;
      } else {
        cache_state[track] = 0; // failed, allow retry
      }
      cache_cv.notify_all();
    } else if (expected == 1) {
      // Another thread is loading this track — wait for it.
      std::unique_lock<std::mutex> lock(cache_cv_mutex);
      cache_cv.wait(lock, [&] { return cache_state[track].load() != 1; });
    }
    // expected == 2: already ready, nothing to do.
  };

  std::signal(SIGINT, signal_handler);
  std::signal(SIGWINCH, resize_handler);

  logfile = fopen("/tmp/player_debug.log", "w");
  if (logfile) {
    fprintf(logfile, "=== Player debug log ===\n");
    fflush(logfile);
  }

  player::init_planck_epoch();
  const float seek_delta_sec = player::novs_to_seconds(0x10);

  if (start_track < 0 || start_track >= static_cast<int>(playlist.size()))
    start_track = 0;
  player::PlayerState state(track_lengths, seek_delta_sec, start_track);
  player::TerminalInput input;
  player::MediaRemote media_remote;
  player::Display display;
  player::LyricsLog lyrics(std::move(all_lyrics));
  int last_logged_track = -1;

  display.hide_cursor();
  std::atexit([] { std::cout << "\033[?25h" << std::flush; });

  ensure_cached(start_track); // decode first track eagerly for instant start

  std::vector<int> prev_cache(playlist.size(), 0);
  prev_cache[start_track] = 2;

  display.draw_full_screen(state.current_track(), state.paused(), playlist);

  // Preload the other tracks in background without blocking playback. With
  // --start-from, tracks before the starting one need caching too.
  std::atomic<bool> preload_stop{false};
  std::thread preload_thread([&] {
    for (size_t i = 0; i < playlist.size() && !preload_stop; ++i) {
      ensure_cached(static_cast<int>(i));
    }
  });

  ma_sound sound;
  bool sound_initialized = false;
  bool finished = false;
  std::string last_elapsed_str;
  int pending_track = -1;

  constexpr ma_uint32 sound_flags = MA_SOUND_FLAG_DECODE;

  auto execute = [&](const std::vector<player::Effect> &effects) {
    for (const auto &effect : effects) {
      if (const auto *lt = std::get_if<player::LoadTrack>(&effect)) {
        if (logfile)
          fprintf(logfile, "  EXEC LoadTrack{%d, %.6f}\n", lt->track_index,
                  lt->seek_to_seconds);
        if (cache_state[lt->track_index] == 2) {
          // Already cached — instant init
          if (sound_initialized)
            ma_sound_uninit(&sound);
          if (ma_sound_init_from_file(
                  &engine, playlist[lt->track_index].second.c_str(),
                  sound_flags, nullptr, nullptr, &sound) != MA_SUCCESS) {
            sound_initialized = false;
            continue;
          }
          sound_initialized = true;
          pending_track = -1;
          if (lt->seek_to_seconds > 0)
            ma_sound_seek_to_second(&sound, lt->seek_to_seconds);
        } else {
          // Not cached — defer audio init
          if (sound_initialized)
            ma_sound_uninit(&sound);
          sound_initialized = false;
          pending_track = lt->track_index;
        }
        last_elapsed_str.clear();
      } else if (const auto *st = std::get_if<player::SeekTo>(&effect)) {
        if (logfile)
          fprintf(logfile, "  EXEC SeekTo{%.6f} (reinit)\n", st->seconds);
        if (sound_initialized) {
          // Reinit sound to guarantee seek takes effect.
          // miniaudio's internal buffers cause ma_sound_seek_to_second to
          // silently fail on rapid seeks. Full reinit with pre-decoded data
          // (MA_SOUND_FLAG_DECODE) is both reliable and fast because
          // ensure_cached() keeps the decoded PCM in the resource manager.
          const auto &file = playlist[state.current_track()].second;
          ma_sound_uninit(&sound);
          if (ma_sound_init_from_file(&engine, file.c_str(), sound_flags,
                                      nullptr, nullptr, &sound) == MA_SUCCESS) {
            sound_initialized = true;
            ma_sound_seek_to_second(&sound, st->seconds);
          } else {
            sound_initialized = false;
          }
          last_elapsed_str.clear();
        }
      } else if (std::holds_alternative<player::Start>(effect)) {
        if (logfile)
          fprintf(logfile, "  EXEC Start\n");
        if (sound_initialized)
          ma_sound_start(&sound);
      } else if (std::holds_alternative<player::Stop>(effect)) {
        if (logfile)
          fprintf(logfile, "  EXEC Stop\n");
        if (sound_initialized)
          ma_sound_stop(&sound);
      } else if (std::holds_alternative<player::Finished>(effect)) {
        if (logfile)
          fprintf(logfile, "  EXEC Finished\n");
        finished = true;
      }
    }
    if (logfile)
      fflush(logfile);
  };

  execute(state.start());

  while (!finished && !stop_requested) {
    int old_track = state.current_track();
    bool old_paused = state.paused();

    if (resize_requested) {
      resize_requested = 0;
      std::cout << "\033[2J" << std::flush;
      display.draw_full_screen(state.current_track(), state.paused(), playlist,
                               true);
      for (int i = 0; i < (int)playlist.size(); ++i) {
        if (cache_state[i].load() == 1)
          display.draw_track_line(i, state.current_track(), state.paused(),
                                  playlist, true);
      }
      last_elapsed_str.clear();
    }

    auto actions = input.poll_actions();
    auto remote_actions = media_remote.poll_actions();
    if (!remote_actions.empty()) {
      if (logfile) {
        fprintf(logfile, "[remote] count=%zu:", remote_actions.size());
        for (const auto &a : remote_actions)
          fprintf(logfile, " %s", action_name(a));
        fprintf(logfile, "\n");
        fflush(logfile);
      }
      actions.insert(actions.end(), remote_actions.begin(),
                     remote_actions.end());
    }
    if (!actions.empty()) {
      if (logfile) {
        fprintf(logfile, "[actions] count=%zu:", actions.size());
        for (const auto &a : actions)
          fprintf(logfile, " %s", action_name(a));
        fprintf(logfile, "\n");
        fprintf(logfile,
                "  state BEFORE process: track=%d pos=%.6f "
                "seeking=%d paused=%d\n",
                state.current_track(), state.position(), !state.finished(),
                state.paused());
        fflush(logfile);
      }
      auto effects = state.process(std::move(actions));
      if (logfile) {
        fprintf(logfile,
                "  state AFTER process:  track=%d pos=%.6f "
                "paused=%d finished=%d\n",
                state.current_track(), state.position(), state.paused(),
                state.finished());
      }
      log_effects("process", effects);
      execute(effects);
    }

    if (pending_track >= 0 && cache_state[pending_track] == 2) {
      const auto &file = playlist[pending_track].second;
      if (ma_sound_init_from_file(&engine, file.c_str(), sound_flags, nullptr,
                                  nullptr, &sound) == MA_SUCCESS) {
        sound_initialized = true;
        if (state.position() > 0)
          ma_sound_seek_to_second(&sound, state.position());
        if (!state.paused())
          ma_sound_start(&sound);
      }
      pending_track = -1;
      last_elapsed_str.clear();
    }

    if (sound_initialized) {
      float audio_cursor = 0;
      ma_sound_get_cursor_in_seconds(&sound, &audio_cursor);
      bool at_end = ma_sound_at_end(&sound) == MA_TRUE;
      bool caught_up = player::seconds_to_novs(audio_cursor) ==
                       player::seconds_to_novs(state.position());
      auto tick_effects = state.tick(audio_cursor, at_end, caught_up);
      if (logfile && (!tick_effects.empty() || !caught_up)) {
        fprintf(logfile,
                "[tick] audio_cursor=%.6f at_end=%d caught_up=%d "
                "state.pos=%.6f novs(audio)=0x%X novs(pos)=0x%X\n",
                audio_cursor, at_end, caught_up, state.position(),
                player::seconds_to_novs(audio_cursor),
                player::seconds_to_novs(state.position()));
        log_effects("tick", tick_effects);
        fflush(logfile);
      }
      execute(tick_effects);
    }

    for (int i = 0; i < (int)playlist.size(); ++i) {
      int cs = cache_state[i].load();
      if (cs != prev_cache[i]) {
        prev_cache[i] = cs;
        bool loading = (cs == 1);
        display.draw_track_line(i, state.current_track(), state.paused(),
                                playlist, loading);
        if (i == state.current_track())
          last_elapsed_str.clear();
      }
    }

    if (state.current_track() != old_track) {
      display.draw_track_line(old_track, state.current_track(), state.paused(),
                              playlist, cache_state[old_track].load() == 1);
    }
    if (state.current_track() != old_track || state.paused() != old_paused) {
      display.draw_track_line(state.current_track(), state.current_track(),
                              state.paused(), playlist,
                              cache_state[state.current_track()].load() == 1);
      // draw_track_line clears to end of line, erasing the timer.
      // Force a timer redraw by invalidating the cached string.
      last_elapsed_str.clear();
    }

    auto new_lines = lyrics.update(state.current_track(), state.position());
    if (!new_lines.empty()) {
      std::vector<std::pair<std::string, std::string>> rows;
      if (state.current_track() != last_logged_track) {
        last_logged_track = state.current_track();
        char index[8];
        snprintf(index, sizeof(index), "%X", state.current_track());
        rows.push_back({"", std::string("-- 0x") + index + "  " +
                                playlist[state.current_track()].first + " --"});
      }
      for (const auto &line : new_lines)
        rows.push_back({player::seconds_to_nov_str(line.seconds), line.text});
      display.log_lines(rows, state.current_track(), state.paused(), playlist);
      // log_lines redraws every track line; restore preload markers and the
      // timer it wiped.
      for (int i = 0; i < (int)playlist.size(); ++i) {
        if (cache_state[i].load() == 1)
          display.draw_track_line(i, state.current_track(), state.paused(),
                                  playlist, true);
      }
      last_elapsed_str.clear();
    }

    if (!state.finished()) {
      std::string elapsed_str = player::seconds_to_nov_str(state.position());
      std::string total_str = player::seconds_to_nov_str(state.track_length());
      if (elapsed_str != last_elapsed_str) {
        last_elapsed_str = elapsed_str;
        display.draw_time(state.current_track(), elapsed_str, total_str);
      }
    }

    media_remote.update_now_playing(playlist[state.current_track()].first,
                                    state.track_length(), state.position(),
                                    state.paused());

    // Sleeps and delivers media-remote callbacks in one step.
    media_remote.pump(0.010);
  }

  preload_stop = true;
  preload_thread.join();

  if (sound_initialized)
    ma_sound_uninit(&sound);
  for (size_t i = 0; i < cache.size(); ++i) {
    if (cache_state[i] == 2)
      ma_sound_uninit(&cache[i]);
  }
  ma_engine_uninit(&engine);
  display.move_to_end(static_cast<int>(playlist.size()));
  display.show_cursor();
  if (logfile) {
    fprintf(logfile, "=== Player exiting ===\n");
    fclose(logfile);
  }
  // Exit 0 only when the album played to the end. 'q' returns its own ASCII
  // code; Ctrl-C returns the shell's 128+SIGINT convention.
  if (state.quit())
    return 'q';
  if (stop_requested)
    return 128 + SIGINT;
  return 0;
}
