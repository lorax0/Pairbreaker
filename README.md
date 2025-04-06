# Pairbreaker

Pairbreaker is a five-in-a-row board game with captures, written in C++23.

## Rules

Black starts. You win by getting five (or more) stones in a row, or by capturing ten stones. You
capture a pair by surrounding two enemy stones in a line: `X O O X`. Placing your own stone between
two enemy stones (`X O _ X`) does not get it captured.

By default the tournament rule is on: Black's first stone goes on the centre, and Black's second
stone has to be at least 3 points away from it.

There are two variants:

- **Classic**: pairs can be captured, and ten captured stones win
- **Keryo**: three stones can be captured too (`X O O O X`), and fifteen captured
  stones win

The board can be anything from 9×9 to 19×19.

## Building

Requires CMake 3.25+, Ninja and GCC 14+ or Clang 19+.

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

The `debug` preset builds with AddressSanitizer and UBSan.
