#include "pairbreaker/record.hpp"

#include <sstream>

#include "pairbreaker/notation.hpp"

namespace pairbreaker {

namespace {

constexpr std::string_view kMagic = "pairbreaker";
constexpr int kVersion = 1;

std::unexpected<std::string> fail(int line, const std::string& message) {
    return std::unexpected("line " + std::to_string(line) + ": " + message);
}

}  // namespace

std::string_view toString(Seat seat) {
    switch (seat) {
        case Seat::Human:
            return "human";
        case Seat::Easy:
            return "easy";
        case Seat::Medium:
            return "medium";
        case Seat::Hard:
            return "hard";
    }
    return "human";
}

std::optional<Seat> parseSeat(std::string_view text) {
    for (const Seat seat : {Seat::Human, Seat::Easy, Seat::Medium, Seat::Hard}) {
        if (text == toString(seat)) {
            return seat;
        }
    }
    return std::nullopt;
}

GameRecord recordOf(const Game& game, std::array<Seat, 2> seats) {
    GameRecord record{.rules = game.rules(), .seats = seats, .moves = {}};
    record.moves.reserve(game.history().size());
    for (const Move& move : game.history()) {
        record.moves.push_back(move.point);
    }
    return record;
}

std::string serialize(const GameRecord& record) {
    std::string out = std::string(kMagic) + ' ' + std::to_string(kVersion) + '\n';
    out += record.rules.tournament ? "rules tournament\n" : "rules free\n";
    if (record.rules.variant == Variant::Keryo) {
        out += "variant keryo\n";
    }
    if (record.rules.size != kMaxSize) {
        out += "size " + std::to_string(record.rules.size) + '\n';
    }
    out += "black " + std::string(toString(record.seats[0])) + '\n';
    out += "white " + std::string(toString(record.seats[1])) + '\n';
    out += "moves";
    for (std::size_t i = 0; i < record.moves.size(); ++i) {
        out += (i > 0 && i % 20 == 0) ? "\nmoves " : " ";
        out += toString(record.moves[i]);
    }
    out += '\n';
    return out;
}

std::expected<GameRecord, std::string> parseRecord(std::string_view text) {
    GameRecord record;
    std::istringstream input{std::string(text)};
    std::string line;
    int number = 0;
    bool header = false;

    while (std::getline(input, line)) {
        ++number;
        std::istringstream words(line);
        std::string key;
        if (!(words >> key) || key.starts_with('#')) {
            continue;
        }

        if (!header) {
            int version = 0;
            if (key != kMagic || !(words >> version)) {
                return fail(number, "not a Pairbreaker save file");
            }
            if (version != kVersion) {
                return fail(number, "unsupported save version " + std::to_string(version));
            }
            header = true;
            continue;
        }

        if (key == "rules") {
            std::string value;
            words >> value;
            if (value != "tournament" && value != "free") {
                return fail(number, "rules must be 'tournament' or 'free'");
            }
            record.rules.tournament = value == "tournament";
        } else if (key == "variant") {
            std::string value;
            words >> value;
            if (value != "classic" && value != "keryo") {
                return fail(number, "variant must be 'classic' or 'keryo'");
            }
            record.rules.variant = value == "keryo" ? Variant::Keryo : Variant::Classic;
        } else if (key == "size") {
            int size = 0;
            words >> size;
            record.rules.size = size;
            if (!record.rules.valid()) {
                return fail(number, "board size must be between " + std::to_string(kMinSize) +
                                        " and " + std::to_string(kMaxSize));
            }
        } else if (key == "black" || key == "white") {
            std::string value;
            words >> value;
            const auto seat = parseSeat(value);
            if (!seat) {
                return fail(number, "unknown player '" + value + "'");
            }
            record.seats[key == "black" ? 0 : 1] = *seat;
        } else if (key == "moves") {
            std::string word;
            while (words >> word) {
                const auto point = parsePoint(word);
                if (!point) {
                    return fail(number, "'" + word + "' is not a point");
                }
                record.moves.push_back(*point);
            }
        } else {
            return fail(number, "unknown keyword '" + key + "'");
        }
    }

    if (!header) {
        return std::unexpected("not a Pairbreaker save file");
    }
    return record;
}

std::expected<Game, std::string> replay(const GameRecord& record) {
    Game game(record.rules);
    for (std::size_t i = 0; i < record.moves.size(); ++i) {
        if (const MoveError error = game.play(record.moves[i]); error != MoveError::None) {
            return std::unexpected("move " + std::to_string(i + 1) + " (" +
                                   toString(record.moves[i]) + "): " + describe(error));
        }
    }
    return game;
}

}  // namespace pairbreaker
