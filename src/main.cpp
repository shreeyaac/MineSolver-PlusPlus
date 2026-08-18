#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "board.hpp"
#include "bot.hpp"
#include "solver.hpp"

namespace {

struct Difficulty {
  const char* name;
  int rows, cols, mines;
};

const Difficulty kLevels[] = {
    {"beginner", 9, 9, 10},
    {"intermediate", 16, 16, 40},
    {"expert", 16, 30, 99},
};

const Difficulty* lookup(const std::string& name) {
  for (const auto& level : kLevels)
    if (name == level.name) return &level;
  return nullptr;
}

void print(const ms::Board& board) {
  std::printf("    ");
  for (int c = 0; c < board.cols(); ++c) std::printf("%2d", c % 10);
  std::printf("\n");
  for (int r = 0; r < board.rows(); ++r) {
    std::printf("%3d ", r % 100);
    for (int c = 0; c < board.cols(); ++c) {
      switch (board.view(r, c)) {
        case ms::View::Hidden: std::printf(" ."); break;
        case ms::View::Flagged: std::printf(" F"); break;
        case ms::View::Revealed: {
          int n = board.adjacent(r, c);
          if (n == 0) std::printf("  ");
          else std::printf("%2d", n);
          break;
        }
      }
    }
    std::printf("\n");
  }
}

// Monte Carlo harness: plays `games` independent boards and reports the
// win rate, which is what the solver is ultimately judged on.
int simulate(const Difficulty& level, int games, uint64_t seed) {
  int wins = 0, guesses = 0;
  for (int g = 0; g < games; ++g) {
    ms::Board board(level.rows, level.cols, level.mines, seed + g);
    ms::Bot::Stats stats;
    if (ms::Bot::play(board, &stats)) ++wins;
    guesses += stats.guesses;
  }
  std::printf("%-13s %4d games  %6.1f%% win rate  %5.2f guesses/game\n",
              level.name, games, 100.0 * wins / games,
              static_cast<double>(guesses) / games);
  return wins;
}

void demo(const Difficulty& level, uint64_t seed) {
  ms::Board board(level.rows, level.cols, level.mines, seed);
  ms::Bot::Stats stats;
  bool won = ms::Bot::play(board, &stats);
  print(board);
  std::printf("\n%s after %d moves (%d guesses)\n", won ? "Solved" : "Lost",
              stats.movesPlayed, stats.guesses);
}

void usage() {
  std::printf(
      "usage: minesolver [--demo LEVEL] [--games N] [--seed S]\n"
      "  levels: beginner | intermediate | expert\n"
      "  with no --demo, runs the Monte Carlo harness on every level\n");
}

}  // namespace

int main(int argc, char** argv) {
  std::string demoLevel;
  int games = 200;
  uint64_t seed = 42;

  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--demo") && i + 1 < argc) demoLevel = argv[++i];
    else if (!std::strcmp(argv[i], "--games") && i + 1 < argc) games = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--seed") && i + 1 < argc) seed = std::strtoull(argv[++i], nullptr, 10);
    else { usage(); return argv[i][0] == '-' ? 1 : 0; }
  }

  if (!demoLevel.empty()) {
    const Difficulty* level = lookup(demoLevel);
    if (!level) { usage(); return 1; }
    demo(*level, seed);
    return 0;
  }

  for (const auto& level : kLevels) simulate(level, games, seed);
  return 0;
}
