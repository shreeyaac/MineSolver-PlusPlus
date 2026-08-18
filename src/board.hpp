#pragma once
#include <cstdint>
#include <random>
#include <vector>

namespace ms {

enum class View : uint8_t { Hidden, Revealed, Flagged };

// A Minesweeper board with deferred mine placement, so the first click is
// always safe (mines are laid out after it, avoiding it and its neighbours).
class Board {
 public:
  Board(int rows, int cols, int mines, uint64_t seed);

  int rows() const { return rows_; }
  int cols() const { return cols_; }
  int mines() const { return mines_; }
  bool lost() const { return lost_; }
  bool won() const { return !lost_ && revealed_ == rows_ * cols_ - mines_; }
  bool over() const { return lost_ || won(); }

  View view(int r, int c) const { return view_[idx(r, c)]; }
  // Number of adjacent mines. Only meaningful for revealed cells.
  int adjacent(int r, int c) const { return adj_[idx(r, c)]; }
  int flagsPlaced() const { return flags_; }
  int minesRemaining() const { return mines_ - flags_; }

  bool inBounds(int r, int c) const {
    return r >= 0 && r < rows_ && c >= 0 && c < cols_;
  }
  std::vector<int> neighbours(int r, int c) const;
  int idx(int r, int c) const { return r * cols_ + c; }
  int rowOf(int i) const { return i / cols_; }
  int colOf(int i) const { return i % cols_; }

  // Reveals a cell, flood-filling outward through zero-count cells (BFS).
  // Returns the cells uncovered by this move; empty if the move was a no-op.
  std::vector<int> reveal(int r, int c);
  void flag(int r, int c);

  // Stack-based undo: rolls back the most recent reveal or flag.
  bool undo();

 private:
  struct Move {
    bool wasFlag;
    int cell;
    std::vector<int> uncovered;
    bool lostBefore;
  };

  void placeMines(int safeR, int safeC);

  int rows_, cols_, mines_;
  bool placed_ = false;
  bool lost_ = false;
  int revealed_ = 0;
  int flags_ = 0;
  std::mt19937_64 rng_;
  std::vector<uint8_t> mine_;
  std::vector<uint8_t> adj_;
  std::vector<View> view_;
  std::vector<Move> history_;
};

}  // namespace ms
