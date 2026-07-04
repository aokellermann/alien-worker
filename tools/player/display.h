#ifndef TOOLS_PLAYER_DISPLAY_H_
#define TOOLS_PLAYER_DISPLAY_H_

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace player {

void init_planck_epoch();
uint16_t seconds_to_novs(float seconds);
float novs_to_seconds(uint16_t novs);
std::string novs_to_str(uint16_t novs);
std::string seconds_to_nov_str(float seconds);

class Display {
public:
  void draw_full_screen(
      int current_track, bool paused,
      const std::vector<std::pair<std::string, std::string>> &playlist,
      bool at_bottom = false);
  void draw_track_line(
      int track_index, int current_track, bool paused,
      const std::vector<std::pair<std::string, std::string>> &playlist,
      bool loading);
  void draw_time(int track_index, const std::string &elapsed,
                 const std::string &total);
  // Prints log rows into the terminal flow above the player block and
  // redraws the block below them, pinned against the bottom of the screen;
  // scrolled-off rows land in the terminal's native scrollback. Each row is
  // a (timestamp, text) pair; an empty timestamp renders the whole row dim
  // (used for track separators). Skipped when the terminal is too short to
  // fit the block plus one log row.
  void
  log_lines(const std::vector<std::pair<std::string, std::string>> &rows,
            int current_track, bool paused,
            const std::vector<std::pair<std::string, std::string>> &playlist);
  void hide_cursor();
  void show_cursor();
  void move_to_end(int playlist_size);

private:
  void redraw_block(
      int current_track, bool paused,
      const std::vector<std::pair<std::string, std::string>> &playlist);
  int get_cursor_row();
  static void terminal_size(int &rows, int &cols);

  int screen_top_row_ = 0;
  static constexpr int kHeaderLines = 3;
  static constexpr int kTimeColumn = 50;
};

} // namespace player

#endif // TOOLS_PLAYER_DISPLAY_H_
