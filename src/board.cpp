#include "board.hpp"

#include <algorithm>
#include <numeric>
#include <queue>

namespace ms {

Board::Board(int rows, int cols, int mines, uint64_t seed)
    : rows_(rows),
      cols_(cols),
      mines_(mines),
      rng_(seed),
      mine_(rows * cols, 0),
      adj_(rows * cols, 0),
      view_(rows * cols, View::Hidden) {}

std::vector<int> Board::neighbours(int r, int c) const {
  std::vector<int> out;
  out.reserve(8);
  for (int dr = -1; dr <= 1; ++dr)
    for (int dc = -1; dc <= 1; ++dc) {
      if (dr == 0 && dc == 0) continue;
      if (inBounds(r + dr, c + dc)) out.push_back(idx(r + dr, c + dc));
    }
  return out;
}

void Board::placeMines(int safeR, int safeC) {
  std::vector<int> pool(rows_ * cols_);
  std::iota(pool.begin(), pool.end(), 0);

  std::vector<uint8_t> blocked(rows_ * cols_, 0);
  blocked[idx(safeR, safeC)] = 1;
  for (int n : neighbours(safeR, safeC)) blocked[n] = 1;
  pool.erase(std::remove_if(pool.begin(), pool.end(),
                            [&](int i) { return blocked[i] != 0; }),
             pool.end());

  std::shuffle(pool.begin(), pool.end(), rng_);
  int toPlace = std::min<int>(mines_, static_cast<int>(pool.size()));
  for (int i = 0; i < toPlace; ++i) mine_[pool[i]] = 1;

  for (int r = 0; r < rows_; ++r)
    for (int c = 0; c < cols_; ++c) {
      int count = 0;
      for (int n : neighbours(r, c)) count += mine_[n];
      adj_[idx(r, c)] = static_cast<uint8_t>(count);
    }
  placed_ = true;
}

std::vector<int> Board::reveal(int r, int c) {
  if (over() || !inBounds(r, c) || view_[idx(r, c)] != View::Hidden) return {};
  if (!placed_) placeMines(r, c);

  Move move{false, idx(r, c), {}, lost_};
  if (mine_[idx(r, c)]) {
    lost_ = true;
    view_[idx(r, c)] = View::Revealed;
    move.uncovered.push_back(idx(r, c));
    history_.push_back(move);
    return move.uncovered;
  }

  // BFS flood-fill: expand only through cells with no adjacent mines.
  std::queue<int> q;
  q.push(idx(r, c));
  view_[idx(r, c)] = View::Revealed;
  ++revealed_;
  move.uncovered.push_back(idx(r, c));

  while (!q.empty()) {
    int cur = q.front();
    q.pop();
    if (adj_[cur] != 0) continue;
    for (int n : neighbours(rowOf(cur), colOf(cur))) {
      if (view_[n] != View::Hidden) continue;
      view_[n] = View::Revealed;
      ++revealed_;
      move.uncovered.push_back(n);
      q.push(n);
    }
  }

  history_.push_back(move);
  return move.uncovered;
}

void Board::flag(int r, int c) {
  if (over() || !inBounds(r, c)) return;
  int i = idx(r, c);
  if (view_[i] == View::Revealed) return;
  if (view_[i] == View::Hidden) {
    view_[i] = View::Flagged;
    ++flags_;
  } else {
    view_[i] = View::Hidden;
    --flags_;
  }
  history_.push_back(Move{true, i, {}, lost_});
}

bool Board::undo() {
  if (history_.empty()) return false;
  Move move = history_.back();
  history_.pop_back();

  if (move.wasFlag) {
    if (view_[move.cell] == View::Flagged) {
      view_[move.cell] = View::Hidden;
      --flags_;
    } else {
      view_[move.cell] = View::Flagged;
      ++flags_;
    }
    return true;
  }

  for (int cell : move.uncovered) {
    view_[cell] = View::Hidden;
    if (!mine_[cell]) --revealed_;
  }
  lost_ = move.lostBefore;
  return true;
}

}  // namespace ms
