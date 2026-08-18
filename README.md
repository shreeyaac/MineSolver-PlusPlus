# MineSolver++

A constraint-based Minesweeper engine and autonomous solver in C++17. No
dependencies, no build system beyond a Makefile.

```bash
make          # build
./minesolver  # run the Monte Carlo harness on all three levels
```

## What it does

**Board** (`src/board.hpp`) — mines are placed *after* the first click and kept
off it and its neighbours, so the opening move is always safe. Revealing a cell
with no adjacent mines flood-fills outward by BFS. Every reveal and flag is
pushed to a history stack, so `undo()` rolls back a whole flood-fill as one
move.

**Solver** (`src/solver.hpp`) — treats the board as a constraint-satisfaction
problem, where each revealed number says "exactly *k* of these hidden
neighbours are mines".

1. *Worklist propagation.* A constraint whose remaining count hits zero marks
   all its cells safe; one that is saturated marks them all mines. Each
   resolved cell shrinks its other constraints, which go back on the worklist.
   This alone handles most of a game.
2. *Union-Find grouping.* Whatever survives is split into components that share
   no cells, so each can be solved independently instead of as one exponential
   blob.
3. *Backtracking enumeration.* Each component is enumerated exhaustively, and
   the per-component solution counts are combined by convolution, weighted by
   how many ways the leftover mines fit into the cells no clue touches. That
   yields the **exact** probability that each cell is a mine, not an estimate.

Certainty is read off the raw solution counts rather than the weighted
probabilities — those weights span many orders of magnitude, and a cell that is
a mine in only one rare branch rounds to probability zero while remaining
perfectly possible.

**Bot** (`src/bot.hpp`) — plays every proven-safe cell, and when nothing is
certain, takes the lowest-probability cell off a priority queue. Cells that no
clue touches compete on their own probability, so it will guess into open space
when the frontier looks worse than the background rate.

## Results

Win rate over 1000 simulated games per level (`./minesolver --games 1000`):

| Level        | Grid    | Mines | Win rate | Guesses/game |
|--------------|---------|-------|----------|--------------|
| Beginner     | 9 × 9   | 10    | 96.4%    | 0.12         |
| Intermediate | 16 × 16 | 40    | 85.4%    | 0.62         |
| Expert       | 16 × 30 | 99    | 39.7%    | 4.00         |

Expert sits near the ceiling for a solver that plays one move at a time on
exact probabilities; the remaining losses are forced guesses, which is why the
expert guess count is so much higher. Roughly 40% is in line with the best
published probability-based solvers.

## Correctness

The deductions are verified against ground truth by revealing each claimed cell
and undoing it: across ~37k deductions on intermediate boards and ~65k on
expert, every cell called safe was safe and every cell called a mine was a mine.

## Usage

```bash
./minesolver                        # harness on all levels, 200 games each
./minesolver --games 1000           # more games
./minesolver --demo expert --seed 7 # play one board and print the result
```

## Layout

```
src/board.hpp   board state, BFS flood-fill, safe first move, undo stack
src/solver.hpp  CSP propagation, Union-Find grouping, exact probabilities
src/bot.hpp     autonomous play with risk-minimising guesses
src/main.cpp    CLI, board rendering, Monte Carlo harness
```
