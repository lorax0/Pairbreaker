# Pairbreaker

Pairbreaker is a five-in-a-row board game with captures, written in C++23. It runs in the terminal
and in the browser (the same code compiled to WebAssembly), with a bot based on alpha-beta search.

## Rules

Black starts. You win by getting five (or more) stones in a row, or by capturing ten stones. You
capture a pair by surrounding two enemy stones in a line: `X O O X`. Placing your own stone between
two enemy stones (`X O _ X`) does not get it captured.

By default the tournament rule is on: Black's first stone goes on the centre, and Black's second
stone has to be at least 3 points away from it. `--free` turns it off.

There are two variants:

- **Classic**: pairs can be captured, and ten captured stones win
- **Keryo** (`--keryo`): three stones can be captured too (`X O O O X`), and fifteen captured
  stones win

The board can be anything from 9×9 to 19×19 (`--size 13`).

## Building

Requires CMake 3.25+, Ninja and GCC 14+ or Clang 19+.

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

The `debug` preset builds with AddressSanitizer and UBSan.

To build and serve the browser version locally:

```bash
emcmake cmake --preset web
cmake --build --preset web
python3 -m http.server -d build/web/site 8000
```

## Usage

```bash
pairbreaker                                # you as Black against the medium bot
pairbreaker --white hard --think 2000
pairbreaker --keryo --size 13
pairbreaker --black hard --white medium    # bot against bot
pairbreaker --load pairbreaker-save.txt
```

Moves are entered as coordinates, like `K10`. The other commands are `undo`, `hint`,
`save [file]`, `load file`, `new` and `quit`. `pairbreaker --help` lists all the options.

```
     A B C D E F G H J K L M N O P Q R S T
 11  . . . . . . . . . . . . . . . . . . .  11
 10  . . . + . . . . O X . . X(O). + . . .  10
  9  . . . . . . . . . . . . . . . . . . .   9

  Black X  human  captures 0/10
  White O  medium bot  captures 0/10

White played O10.
Black X to move:
```

The save file is a short text file with the moves only:

```
pairbreaker 1
rules tournament
variant keryo
size 13
black human
white hard
moves G7 H8 K10 H6
```

In the browser version you can also pick the variant and board size. Your results against each
bot are kept in the browser's local storage.

## Bot

The bot runs negamax with alpha-beta pruning (`src/core/ai.cpp`).

- **Evaluation.** The score is a sum over every five-point line that holds stones of only one
  colour; more stones in a line means more points. Captured stones also count. So does every pair
  (or three, in Keryo) that could be captured on the next move. The score is updated after each
  move only for the lines that changed.
- **Move ordering.** Only empty points near existing stones are considered, sorted by a quick
  estimate. The search looks at the best 24 at the root and the best 10 deeper down.
- **Transposition table.** Positions are hashed with Zobrist keys (stones, side to move, captured
  stones), and results are stored in a 256k-entry table. The table also gives the best move from
  earlier searches, which is tried first. At depth 6 this cuts the searched nodes by about 40%.
- **VCF.** Before the normal search, the hard bot looks for a win by continuous fours: a sequence
  of moves that each threaten to win at once, so the opponent can only block (or capture a stone
  out of the threat). This finds wins far deeper than the alpha-beta depth.

Levels:

- easy: depth 1, with a lot of randomness
- medium: depth 2, with a little randomness
- hard: VCF, then iterative deepening until the time runs out (1 s by default). It usually
  reaches depth 7–8.

### Arena

`pairbreaker-arena` plays the levels against each other in parallel and computes Elo ratings. "random"
is the bot from the first version of this project, which put stones on random points. Results of
`pairbreaker-arena --games 40 --think 1000` (40 games per pairing, colours swapped every game):

| Pairing | Wins | Draws | Losses |
|---|---|---|---|
| random vs easy | 0 | 0 | 40 |
| random vs medium | 0 | 0 | 40 |
| random vs hard | 0 | 0 | 40 |
| easy vs medium | 0 | 0 | 40 |
| easy vs hard | 0 | 0 | 40 |
| medium vs hard | 3 | 0 | 37 |

| Bot | Elo |
|---|---|
| random | 0 |
| easy | 577 |
| medium | 1121 |
| hard | 1494 |

A pairing that ends 40:0 says little about the exact gap. The ratings come from a maximum
likelihood fit with one virtual draw per pairing, which keeps them finite.
