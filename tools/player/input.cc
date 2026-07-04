#include "input.h"

#include <unistd.h>

namespace player {

TerminalInput::TerminalInput() {
  tcgetattr(STDIN_FILENO, &original_termios_);
  struct termios raw = original_termios_;
  raw.c_lflag &= ~(ICANON | ECHO);
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 0;
  tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

TerminalInput::~TerminalInput() {
  tcsetattr(STDIN_FILENO, TCSANOW, &original_termios_);
}

std::vector<Action> TerminalInput::poll_actions() {
  std::vector<Action> actions;
  char c;
  while (read(STDIN_FILENO, &c, 1) > 0) {
    if (c == 'q') {
      actions.push_back(Action::Quit);
    } else if (c == ' ') {
      actions.push_back(Action::TogglePause);
    } else if (c == 27) {
      char seq[2];
      if (read(STDIN_FILENO, &seq[0], 1) > 0 &&
          read(STDIN_FILENO, &seq[1], 1) > 0) {
        if (seq[0] == '[') {
          if (seq[1] == 'A')
            actions.push_back(Action::SkipBackward);
          else if (seq[1] == 'B')
            actions.push_back(Action::SkipForward);
          else if (seq[1] == 'C')
            actions.push_back(Action::SeekForward);
          else if (seq[1] == 'D')
            actions.push_back(Action::SeekBackward);
        }
      }
    }
  }
  return actions;
}

} // namespace player
