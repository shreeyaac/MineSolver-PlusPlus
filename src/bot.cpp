#include "bot.hpp"

#include <queue>
#include <utility>

#include "solver.hpp"

namespace ms {

bool Bot::play(Board& board, Stats* stats) {
  Stats local;
  board.reveal(board.rows() / 2, board.cols() / 2);
  ++local.movesPlayed;

  while (!board.over()) {
    Analysis a = Solver(board).analyse();

    for (int cell : a.mines) board.flag(board.rowOf(cell), board.colOf(cell));

    if (!a.safe.empty()) {
      for (int cell : a.safe) {
        board.reveal(board.rowOf(cell), board.colOf(cell));
        ++local.movesPlayed;
      }
      continue;
    }

    // No certainty left: rank the candidates by risk and take the safest.
    using Candidate = std::pair<double, int>;
    std::priority_queue<Candidate, std::vector<Candidate>,
                        std::greater<Candidate>>
        pq;
    for (size_t i = 0; i < a.frontier.size(); ++i)
      pq.emplace(a.probability[i], a.frontier[i]);

    int offCell = -1;
    for (int i = 0; i < board.rows() * board.cols() && offCell < 0; ++i)
      if (board.view(board.rowOf(i), board.colOf(i)) == View::Hidden) {
        bool touchesClue = false;
        for (int n : board.neighbours(board.rowOf(i), board.colOf(i)))
          if (board.view(board.rowOf(n), board.colOf(n)) == View::Revealed)
            touchesClue = true;
        if (!touchesClue) offCell = i;
      }
    if (offCell >= 0) pq.emplace(a.offFrontierProbability, offCell);

    if (pq.empty()) break;
    int pick = pq.top().second;
    board.reveal(board.rowOf(pick), board.colOf(pick));
    ++local.movesPlayed;
    ++local.guesses;
  }

  if (stats) *stats = local;
  return board.won();
}

}  // namespace ms
