#ifndef TOOLS_PLAYER_INPUT_H_
#define TOOLS_PLAYER_INPUT_H_

#include <termios.h>

#include <vector>

#include "player_state.h"

namespace player {

class TerminalInput {
public:
  TerminalInput();
  ~TerminalInput();

  TerminalInput(const TerminalInput &) = delete;
  TerminalInput &operator=(const TerminalInput &) = delete;

  std::vector<Action> poll_actions();

private:
  struct termios original_termios_;
};

} // namespace player

#endif // TOOLS_PLAYER_INPUT_H_
