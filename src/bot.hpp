#pragma once
#include "board.hpp"

namespace ms {

// Autonomous player: takes every move the solver proves safe, and when none
// exists falls back to the lowest-probability guess available.
class Bot {
 public:
  struct Stats {
    int movesPlayed = 0;
    int guesses = 0;
  };

  // Plays a board to completion from a fixed opening at the centre.
  static bool play(Board& board, Stats* stats = nullptr);
};

}  // namespace ms
