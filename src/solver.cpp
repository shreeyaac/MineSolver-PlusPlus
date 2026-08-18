#include "solver.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <functional>
#include <unordered_map>

namespace ms {
namespace {

// A clue: exactly `need` of `cells` are mines.
struct Constraint {
  std::vector<int> cells;
  int need = 0;
  bool dead = false;
};

struct DisjointSet {
  std::vector<int> parent;
  explicit DisjointSet(int n) : parent(n) {
    for (int i = 0; i < n; ++i) parent[i] = i;
  }
  int find(int x) {
    while (parent[x] != x) x = parent[x] = parent[parent[x]];
    return x;
  }
  void unite(int a, int b) { parent[find(a)] = find(b); }
};

// Enumeration beyond this many cells in one component is not worth the time;
// the analysis falls back to a heuristic and reports itself as inexact.
constexpr int kMaxComponentCells = 24;

long double chooseLog(int n, int k) {
  if (k < 0 || k > n) return -1e18L;
  return std::lgammal(n + 1.0L) - std::lgammal(k + 1.0L) -
         std::lgammal(n - k + 1.0L);
}

}  // namespace

Analysis Solver::analyse() const {
  Analysis out;
  const int cells = board_.rows() * board_.cols();

  // ---- Build constraints from every revealed number touching hidden cells.
  std::vector<Constraint> cons;
  std::vector<uint8_t> onFrontier(cells, 0);
  for (int i = 0; i < cells; ++i) {
    if (board_.view(board_.rowOf(i), board_.colOf(i)) != View::Revealed)
      continue;
    Constraint c;
    c.need = board_.adjacent(board_.rowOf(i), board_.colOf(i));
    for (int n : board_.neighbours(board_.rowOf(i), board_.colOf(i))) {
      View v = board_.view(board_.rowOf(n), board_.colOf(n));
      if (v == View::Flagged) --c.need;
      else if (v == View::Hidden) c.cells.push_back(n);
    }
    if (c.cells.empty()) continue;
    for (int cell : c.cells) onFrontier[cell] = 1;
    cons.push_back(std::move(c));
  }

  int hiddenOff = 0;
  for (int i = 0; i < cells; ++i)
    if (board_.view(board_.rowOf(i), board_.colOf(i)) == View::Hidden &&
        !onFrontier[i])
      ++hiddenOff;

  const int minesOnBoard = board_.minesRemaining();
  out.offFrontierProbability =
      hiddenOff > 0 ? static_cast<double>(minesOnBoard) / hiddenOff : 1.0;
  if (cons.empty()) return out;

  // ---- Worklist propagation: a constraint that is saturated or empty
  // resolves all of its cells, which in turn shrinks its neighbours.
  std::unordered_map<int, std::vector<int>> cellToCons;
  for (size_t ci = 0; ci < cons.size(); ++ci)
    for (int cell : cons[ci].cells) cellToCons[cell].push_back(ci);

  std::deque<int> work;
  for (size_t ci = 0; ci < cons.size(); ++ci) work.push_back(ci);

  std::unordered_map<int, int> decided;  // cell -> 0 safe, 1 mine
  auto decide = [&](int cell, int value) {
    auto it = decided.find(cell);
    if (it != decided.end()) return;
    decided[cell] = value;
    (value == 1 ? out.mines : out.safe).push_back(cell);
    for (int ci : cellToCons[cell]) {
      Constraint& c = cons[ci];
      auto pos = std::find(c.cells.begin(), c.cells.end(), cell);
      if (pos == c.cells.end()) continue;
      c.cells.erase(pos);
      c.need -= value;
      work.push_back(ci);
    }
  };

  while (!work.empty()) {
    Constraint& c = cons[work.front()];
    work.pop_front();
    if (c.dead || c.cells.empty()) continue;
    if (c.need == 0) {
      auto snapshot = c.cells;
      for (int cell : snapshot) decide(cell, 0);
    } else if (c.need == static_cast<int>(c.cells.size())) {
      auto snapshot = c.cells;
      for (int cell : snapshot) decide(cell, 1);
    }
  }

  std::vector<Constraint> live;
  for (auto& c : cons)
    if (!c.cells.empty()) live.push_back(c);

  // Mines proven above are still unflagged on the board and have been stripped
  // out of the constraints, so the enumeration below will never account for
  // them. The budget it works against has to drop them too, or the endgame
  // "frontier mines must equal the budget" inference is off by their count.
  const int minesLeft = minesOnBoard - static_cast<int>(out.mines.size());
  if (hiddenOff > 0)
    out.offFrontierProbability = static_cast<double>(minesLeft) / hiddenOff;

  if (live.empty()) {
    out.exact = true;
    return out;
  }

  // ---- Union-Find: split the surviving constraints into components that
  // share no variables, so each can be enumerated independently.
  std::vector<int> vars;
  std::unordered_map<int, int> varId;
  for (auto& c : live)
    for (int cell : c.cells)
      if (varId.emplace(cell, static_cast<int>(vars.size())).second)
        vars.push_back(cell);

  DisjointSet ds(static_cast<int>(vars.size()));
  for (auto& c : live)
    for (size_t k = 1; k < c.cells.size(); ++k)
      ds.unite(varId[c.cells[0]], varId[c.cells[k]]);

  std::unordered_map<int, int> compId;
  std::vector<std::vector<int>> compVars;
  std::vector<std::vector<int>> compCons;
  for (size_t v = 0; v < vars.size(); ++v) {
    int root = ds.find(static_cast<int>(v));
    auto it = compId.find(root);
    if (it == compId.end()) {
      compId[root] = static_cast<int>(compVars.size());
      compVars.push_back({});
      compCons.push_back({});
      it = compId.find(root);
    }
    compVars[it->second].push_back(static_cast<int>(v));
  }
  for (size_t ci = 0; ci < live.size(); ++ci)
    compCons[compId[ds.find(varId[live[ci].cells[0]])]].push_back(
        static_cast<int>(ci));

  // ---- Per component: backtracking over its cells, tallying how many
  // solutions use k mines and how many of those put a mine on each cell.
  const int nComp = static_cast<int>(compVars.size());
  std::vector<std::vector<long double>> waysByK(nComp);
  std::vector<std::vector<std::vector<long double>>> cellWaysByK(nComp);
  bool exact = true;

  for (int g = 0; g < nComp; ++g) {
    auto& localVars = compVars[g];
    const int n = static_cast<int>(localVars.size());
    if (n > kMaxComponentCells) {
      exact = false;
      waysByK[g].assign(1, 1.0L);
      cellWaysByK[g].assign(n, std::vector<long double>(1, 0.5L));
      continue;
    }
    std::unordered_map<int, int> localIndex;
    for (int k = 0; k < n; ++k) localIndex[vars[localVars[k]]] = k;

    std::vector<Constraint> local;
    for (int ci : compCons[g]) local.push_back(live[ci]);

    waysByK[g].assign(n + 1, 0.0L);
    cellWaysByK[g].assign(n, std::vector<long double>(n + 1, 0.0L));

    std::vector<int> assign(n, -1);
    std::function<void(int, int)> recurse = [&](int pos, int used) {
      if (used > minesLeft) return;
      // Prune against every constraint whose cells are all decided so far.
      for (const auto& c : local) {
        int mines = 0, unknown = 0;
        for (int cell : c.cells) {
          int a = assign[localIndex[cell]];
          if (a == 1) ++mines;
          else if (a < 0) ++unknown;
        }
        if (mines > c.need || mines + unknown < c.need) return;
      }
      if (pos == n) {
        waysByK[g][used] += 1.0L;
        for (int k = 0; k < n; ++k)
          if (assign[k] == 1) cellWaysByK[g][k][used] += 1.0L;
        return;
      }
      for (int value = 0; value <= 1; ++value) {
        assign[pos] = value;
        recurse(pos + 1, used + value);
      }
      assign[pos] = -1;
    };
    recurse(0, 0);
  }

  // ---- Combine components by convolution, weighting each total mine count
  // by the ways the leftover mines fit into the off-frontier cells.
  auto convolve = [](const std::vector<long double>& a,
                     const std::vector<long double>& b) {
    std::vector<long double> r(a.size() + b.size() - 1, 0.0L);
    for (size_t i = 0; i < a.size(); ++i) {
      if (a[i] == 0.0L) continue;
      for (size_t j = 0; j < b.size(); ++j) r[i + j] += a[i] * b[j];
    }
    return r;
  };
  auto weight = [&](int k) -> long double {
    int rest = minesLeft - k;
    if (rest < 0 || rest > hiddenOff) return 0.0L;
    return std::expl(chooseLog(hiddenOff, rest) - chooseLog(hiddenOff, 0));
  };

  std::vector<long double> total{1.0L};
  for (int g = 0; g < nComp; ++g) total = convolve(total, waysByK[g]);

  long double denom = 0.0L, offMines = 0.0L;
  for (size_t k = 0; k < total.size(); ++k) {
    long double w = total[k] * weight(static_cast<int>(k));
    denom += w;
    offMines += w * (minesLeft - static_cast<int>(k));
  }
  if (denom <= 0.0L) {
    out.exact = false;
    return out;
  }
  if (hiddenOff > 0)
    out.offFrontierProbability =
        static_cast<double>(offMines / denom / hiddenOff);

  for (int g = 0; g < nComp; ++g) {
    std::vector<long double> others{1.0L};
    for (int h = 0; h < nComp; ++h)
      if (h != g) others = convolve(others, waysByK[h]);

    // Which mine-counts for this component can occur in a whole-board
    // solution at all. Certainty is read off these raw solution counts, never
    // off the probability: the combinatorial weights span many orders of
    // magnitude, so a cell that is a mine in only one rare branch rounds to
    // probability zero while remaining perfectly possible.
    std::vector<char> feasible(waysByK[g].size(), 0);
    bool anyFeasible = false;
    for (size_t k1 = 0; k1 < waysByK[g].size(); ++k1) {
      if (waysByK[g][k1] == 0.0L) continue;
      for (size_t k2 = 0; k2 < others.size(); ++k2) {
        if (others[k2] == 0.0L) continue;
        int rest = minesLeft - static_cast<int>(k1 + k2);
        if (rest >= 0 && rest <= hiddenOff) {
          feasible[k1] = 1;
          anyFeasible = true;
          break;
        }
      }
    }

    for (size_t k = 0; k < compVars[g].size(); ++k) {
      long double num = 0.0L;
      bool neverMine = true, alwaysMine = true;
      for (size_t k1 = 0; k1 < cellWaysByK[g][k].size(); ++k1) {
        if (!feasible[k1]) continue;
        if (cellWaysByK[g][k][k1] != 0.0L) neverMine = false;
        if (cellWaysByK[g][k][k1] != waysByK[g][k1]) alwaysMine = false;
        if (cellWaysByK[g][k][k1] == 0.0L) continue;
        for (size_t k2 = 0; k2 < others.size(); ++k2) {
          if (others[k2] == 0.0L) continue;
          num += cellWaysByK[g][k][k1] * others[k2] *
                 weight(static_cast<int>(k1 + k2));
        }
      }
      double p = static_cast<double>(num / denom);
      int cell = vars[compVars[g][k]];
      if (exact && anyFeasible && neverMine) out.safe.push_back(cell);
      else if (exact && anyFeasible && alwaysMine) out.mines.push_back(cell);
      else {
        out.frontier.push_back(cell);
        out.probability.push_back(p);
      }
    }
  }

  out.exact = exact;
  return out;
}

}  // namespace ms
