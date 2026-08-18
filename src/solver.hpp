#pragma once
#include <vector>

#include "board.hpp"

namespace ms {

// Result of a full CSP analysis of the current board state.
struct Analysis {
  std::vector<int> safe;              // cells proven mine-free
  std::vector<int> mines;             // cells proven to hold a mine
  std::vector<int> frontier;          // hidden cells touching a revealed number
  std::vector<double> probability;    // P(mine) per frontier cell, same order
  double offFrontierProbability = 1;  // P(mine) for hidden cells with no clue
  bool exact = false;                 // false if enumeration was capped
};

// Constraint-satisfaction solver: worklist propagation over the clue
// constraints, then Union-Find grouping of what survives so each independent
// component can be enumerated by backtracking for exact mine probabilities.
class Solver {
 public:
  explicit Solver(const Board& board) : board_(board) {}
  Analysis analyse() const;

 private:
  const Board& board_;
};

}  // namespace ms
