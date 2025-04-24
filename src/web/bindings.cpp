#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <algorithm>
#include <chrono>
#include <string>

#include "pairbreaker/ai.hpp"
#include "pairbreaker/notation.hpp"
#include "pairbreaker/record.hpp"

namespace {

using emscripten::val;
using namespace pairbreaker;

val pointToJs(Point p) {
    val point = val::object();
    point.set("x", p.x);
    point.set("y", p.y);
    point.set("name", toString(p));
    return point;
}

class WebGame {
public:
    WebGame(bool tournament, bool keryo, int size)
        : game_(Rules{.variant = keryo ? Variant::Keryo : Variant::Classic,
                      .size = std::clamp(size, kMinSize, kMaxSize),
                      .tournament = tournament}) {}

    std::string play(int x, int y) {
        const MoveError error = game_.play({x, y});
        return error == MoveError::None ? std::string() : std::string(describe(error));
    }

    bool undo() { return game_.undo(); }

    bool tournament() const { return game_.rules().tournament; }
    bool keryo() const { return game_.rules().variant == Variant::Keryo; }
    int size() const { return game_.board().size(); }
    int capturesToWin() const { return game_.rules().capturesToWin(); }

    std::string cells() const {
        const Board& board = game_.board();
        std::string out;
        for (int y = 0; y < board.size(); ++y) {
            for (int x = 0; x < board.size(); ++x) {
                const Stone stone = board.at({x, y});
                out += stone == Stone::Black ? 'b' : stone == Stone::White ? 'w' : '.';
            }
        }
        return out;
    }

    bool isLegal(int x, int y) const { return game_.isLegal({x, y}); }
    int toMove() const { return static_cast<int>(indexOf(game_.toMove())); }
    int captures(int player) const {
        return game_.captures(player == 0 ? Player::Black : Player::White);
    }
    int outcome() const { return static_cast<int>(game_.outcome()); }
    int winner() const {
        const auto winner = game_.winner();
        return winner ? static_cast<int>(indexOf(*winner)) : -1;
    }

    val winningRow() const {
        val row = val::array();
        for (const Point p : game_.winningRow()) {
            row.call<void>("push", pointToJs(p));
        }
        return row;
    }

    val history() const {
        val moves = val::array();
        for (const Move& move : game_.history()) {
            val entry = pointToJs(move.point);
            entry.set("player", static_cast<int>(indexOf(move.player)));
            val captured = val::array();
            for (const Point stone : move.capturedStones()) {
                captured.call<void>("push", pointToJs(stone));
            }
            entry.set("captured", captured);
            moves.call<void>("push", entry);
        }
        return moves;
    }

    std::string save(int black, int white) const {
        return serialize(recordOf(game_, {static_cast<Seat>(black), static_cast<Seat>(white)}));
    }

    val load(const std::string& text) {
        val result = val::object();
        const auto record = parseRecord(text);
        auto game = record ? replay(*record) : std::unexpected(record.error());
        if (!game) {
            result.set("error", game.error());
            return result;
        }
        game_ = std::move(*game);
        result.set("black", static_cast<int>(record->seats[0]));
        result.set("white", static_cast<int>(record->seats[1]));
        return result;
    }

    val suggest(int level, int milliseconds, double seed) const {
        const SearchResult result =
            chooseMove(game_, {.level = static_cast<Level>(level),
                               .timeLimit = std::chrono::milliseconds(milliseconds),
                               .depth = 0,
                               .seed = static_cast<std::uint64_t>(seed)});
        val out = pointToJs(result.move);
        out.set("score", result.score);
        out.set("depth", result.depth);
        out.set("nodes", static_cast<double>(result.nodes));
        out.set("winning", result.score >= kWinThreshold);
        out.set("losing", result.score <= -kWinThreshold);
        return out;
    }

private:
    Game game_;
};

}  // namespace

EMSCRIPTEN_BINDINGS(pairbreaker) {
    emscripten::class_<WebGame>("Game")
        .constructor<bool, bool, int>()
        .function("play", &WebGame::play)
        .function("undo", &WebGame::undo)
        .function("tournament", &WebGame::tournament)
        .function("keryo", &WebGame::keryo)
        .function("size", &WebGame::size)
        .function("capturesToWin", &WebGame::capturesToWin)
        .function("cells", &WebGame::cells)
        .function("isLegal", &WebGame::isLegal)
        .function("toMove", &WebGame::toMove)
        .function("captures", &WebGame::captures)
        .function("outcome", &WebGame::outcome)
        .function("winner", &WebGame::winner)
        .function("winningRow", &WebGame::winningRow)
        .function("history", &WebGame::history)
        .function("save", &WebGame::save)
        .function("load", &WebGame::load)
        .function("suggest", &WebGame::suggest);
}
