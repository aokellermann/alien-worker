#include "display.h"

#include <cstdio>
#include <iostream>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

extern "C" {
#include "planckclock.h"
}

namespace player {

namespace {
ptm ptm_epoch;
} // namespace

void init_planck_epoch() {
  struct timespec ts_epoch = {0, 0};
  ptime_at_ts(&ptm_epoch, &ts_epoch);
}

uint16_t seconds_to_novs(float seconds) {
  struct timespec ts;
  ts.tv_sec = static_cast<time_t>(seconds);
  ts.tv_nsec = static_cast<long>((seconds - ts.tv_sec) * 1e9);
  ptm ptm_abs, ptm_dur;
  ptime_at_ts(&ptm_abs, &ts);
  ptm_sub_ptm(&ptm_dur, &ptm_abs, &ptm_epoch);
  return ptm_dur.nov;
}

float novs_to_seconds(uint16_t novs) {
  ptm p = {};
  p.nov = novs;
  ptm result;
  ptm_add_ptm(&result, &p, &ptm_epoch);
  struct timespec ts;
  ts_at_ptm(&ts, &result);
  return static_cast<float>(ts.tv_sec) + ts.tv_nsec / 1e9f;
}

std::string novs_to_str(uint16_t novs) {
  char buf[8];
  if (novs < 0x100) {
    snprintf(buf, sizeof(buf), "%02X", novs);
  } else {
    snprintf(buf, sizeof(buf), "%X:%02X", novs >> 8, novs & 0xFF);
  }
  return buf;
}

std::string seconds_to_nov_str(float seconds) {
  return novs_to_str(seconds_to_novs(seconds));
}

namespace {

// Truncates a UTF-8 string to at most max_cols code points (each counted as
// one column) without splitting a code point.
std::string truncate_utf8(const std::string &s, int max_cols) {
  if (max_cols <= 0)
    return "";
  size_t end = 0;
  int cols = 0;
  while (end < s.size() && cols < max_cols) {
    ++end;
    ++cols;
    while (end < s.size() && (static_cast<uint8_t>(s[end]) & 0xC0) == 0x80)
      ++end;
  }
  return s.substr(0, end);
}

} // namespace

void Display::terminal_size(int &rows, int &cols) {
  struct winsize ws;
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row > 0 &&
      ws.ws_col > 0) {
    rows = ws.ws_row;
    cols = ws.ws_col;
  } else {
    rows = 24;
    cols = 80;
  }
}

void Display::draw_full_screen(
    int current_track, bool paused,
    const std::vector<std::pair<std::string, std::string>> &playlist,
    bool at_bottom) {
  int block_lines = kHeaderLines + static_cast<int>(playlist.size()) + 2;
  if (at_bottom) {
    int rows, cols;
    terminal_size(rows, cols);
    screen_top_row_ = rows - block_lines + 1;
    if (screen_top_row_ < 1)
      screen_top_row_ = 1;
  } else {
    for (int i = 0; i < block_lines; ++i)
      std::cout << "\n";
    std::cout << std::flush;

    int bottom_row = get_cursor_row();
    screen_top_row_ = bottom_row - block_lines;
    if (screen_top_row_ < 1)
      screen_top_row_ = 1;
  }

  redraw_block(current_track, paused, playlist);
}

void Display::redraw_block(
    int current_track, bool paused,
    const std::vector<std::pair<std::string, std::string>> &playlist) {
  std::cout << "\033[" << (screen_top_row_ + 1) << ";2H";
  std::cout << "./alien_worker.sh";

  for (int i = 0; i < static_cast<int>(playlist.size()); ++i) {
    draw_track_line(i, current_track, paused, playlist, false);
  }

  int footer_row =
      screen_top_row_ + kHeaderLines + static_cast<int>(playlist.size()) + 1;
  std::cout << "\033[" << footer_row << ";2H";
  std::cout << "\033[90m"
            << "[Space] Pause/Resume  [\xe2\x86\x90/\xe2\x86\x92] Seek  "
               "[\xe2\x86\x91/\xe2\x86\x93] Skip  [q] Quit"
            << "\033[0m\033[K" << std::flush;
}

void Display::log_lines(
    const std::vector<std::pair<std::string, std::string>> &rows,
    int current_track, bool paused,
    const std::vector<std::pair<std::string, std::string>> &playlist) {
  int block_lines = kHeaderLines + static_cast<int>(playlist.size()) + 2;
  int term_rows, term_cols;
  terminal_size(term_rows, term_cols);
  if (term_rows < block_lines + 1)
    return; // too short to keep the block intact while logging

  // Erase the block, print the rows into the normal flow (newline-induced
  // scrolling is what feeds the terminal's scrollback), then redraw the
  // block below them. Rows are truncated to the terminal width so the
  // cursor row stays predictable without querying the terminal.
  std::cout << "\033[" << screen_top_row_ << ";1H\033[0J";
  for (const auto &[stamp, text] : rows) {
    if (stamp.empty()) {
      std::cout << "\033[90m" << truncate_utf8(text, term_cols - 1)
                << "\033[0m";
    } else {
      std::cout << "\033[90m:" << stamp << "\033[0m  "
                << truncate_utf8(text, term_cols - 4 -
                                           static_cast<int>(stamp.size()));
    }
    std::cout << "\r\n";
  }

  int cursor_row = screen_top_row_ + static_cast<int>(rows.size());
  if (cursor_row > term_rows)
    cursor_row = term_rows;
  int extra_scroll = cursor_row + block_lines - 1 - term_rows;
  if (extra_scroll > 0) {
    std::cout << "\033[" << term_rows << ";1H";
    for (int i = 0; i < extra_scroll; ++i)
      std::cout << "\n";
    cursor_row -= extra_scroll;
  }
  std::cout << std::flush;

  screen_top_row_ = cursor_row;
  redraw_block(current_track, paused, playlist);
}

void Display::draw_track_line(
    int track_index, int current_track, bool paused,
    const std::vector<std::pair<std::string, std::string>> &playlist,
    bool loading) {
  int row = screen_top_row_ + kHeaderLines + track_index;
  std::cout << "\033[" << row << ";1H";

  bool is_current = (track_index == current_track);
  const auto &title = playlist[track_index].first;
  bool is_skit = title.size() >= 2 && title[0] == '#' && title[1] == ' ';

  if (is_current && loading)
    std::cout << "  ~";
  else if (is_current && paused)
    std::cout << " ||";
  else if (is_current)
    std::cout << "  >";
  else if (loading)
    std::cout << "\033[90m  ~\033[0m";
  else
    std::cout << "   ";

  if (is_current)
    std::cout << "\033[1m";

  std::cout << " \033[90m0x\033[0m";
  if (is_current)
    std::cout << "\033[1m";
  std::cout << std::uppercase << std::hex << track_index << std::dec;
  std::cout << "  ";
  if (is_skit)
    std::cout << "\033[32m";
  std::cout << title;
  if (is_skit || is_current)
    std::cout << "\033[0m";
  std::cout << "\033[K" << std::flush;
}

void Display::draw_time(int track_index, const std::string &elapsed,
                        const std::string &total) {
  int row = screen_top_row_ + kHeaderLines + track_index;
  std::cout << "\033[" << row << ";" << kTimeColumn << "H";
  std::cout << "\033[90m:\033[0m\033[1m" << elapsed
            << "\033[0m\033[90m/:\033[0m\033[1m" << total << "\033[0m\033[K"
            << std::flush;
}

void Display::hide_cursor() { std::cout << "\033[?25l" << std::flush; }

void Display::show_cursor() { std::cout << "\033[?25h" << std::flush; }

void Display::move_to_end(int playlist_size) {
  int final_row = screen_top_row_ + kHeaderLines + playlist_size + 2;
  std::cout << "\033[" << final_row << ";1H" << std::flush;
}

int Display::get_cursor_row() {
  struct termios tmp;
  tcgetattr(STDIN_FILENO, &tmp);
  struct termios blocking = tmp;
  blocking.c_cc[VMIN] = 1;
  blocking.c_cc[VTIME] = 1;
  tcsetattr(STDIN_FILENO, TCSANOW, &blocking);

  std::cout << "\033[6n" << std::flush;
  char buf[32];
  int i = 0;
  while (i < static_cast<int>(sizeof(buf) - 1)) {
    if (read(STDIN_FILENO, &buf[i], 1) != 1)
      break;
    if (buf[i] == 'R')
      break;
    ++i;
  }
  buf[i + 1] = '\0';

  tcsetattr(STDIN_FILENO, TCSANOW, &tmp);

  int row = 1;
  sscanf(buf, "\033[%d", &row);
  return row;
}

} // namespace player
