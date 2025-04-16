#include <array>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "pairbreaker/ai.hpp"
#include "pairbreaker/notation.hpp"
#include "pairbreaker/record.hpp"
#include "terminal.hpp"

namespace {

using namespace pairbreaker;

constexpr std::string_view kVersion = PAIRBREAKER_VERSION;
constexpr std::string_view kDefaultSave = "pairbreaker-save.txt";

constexpr std::string_view kUsage = R"(Usage: pairbreaker [options]

Get five in a row or capture enough stones to win.

Options:
  --black SEAT     who plays Black: human, easy, medium, hard (default: human)
  --white SEAT     who plays White (default: medium)
  --free           no tournament rule (Black may open anywhere)
  --keryo          Keryo: threes can be captured too, 15 stones win
  --size N         board size, 9-19 (default: 19)
  --load FILE      continue a saved game
  --think MS       time limit of the hard bot per move (default: 1000)
  --delay MS       pause after each bot move when two bots play (default: 400)
  --seed N         seed for the bots' random choices
  --ascii          draw with X, O and . instead of Unicode stones
  --no-color       no ANSI colours
  --version        print the version and exit
  -h, --help       show this help
)";

constexpr std::string_view kCommands = R"(Commands:
  K10              place a stone (column letter without I, then the row)
  undo             take back your last move (and the bot's reply)
  hint             ask the hard bot for a move
  save [FILE]      save the game (default: pairbreaker-save.txt)
  load FILE        load a saved game
  new              start again with the same players
  help             show this list
  quit             leave the game
)";

struct Options {
    std::array<Seat, 2> seats{Seat::Human, Seat::Medium};
    Rules rules;
    std::optional<std::string> load;
    std::chrono::milliseconds think{1000};
    std::chrono::milliseconds delay{400};
    std::uint64_t seed = 0;
    cli::Style style;
};

std::optional<int> parseNumber(std::string_view text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value < 0) {
        return std::nullopt;
    }
    return value;
}

std::optional<int> parseOptions(int argc, char** argv, Options& options) {
    const std::vector<std::string_view> args(argv + 1, argv + argc);
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg = args[i];
        const auto value = [&]() -> std::optional<std::string_view> {
            if (i + 1 < args.size()) {
                return args[++i];
            }
            std::cerr << "pairbreaker: " << arg << " needs a value\n";
            return std::nullopt;
        };

        if (arg == "-h" || arg == "--help") {
            std::cout << kUsage;
            return 0;
        }
        if (arg == "--version") {
            std::cout << "pairbreaker " << kVersion << '\n';
            return 0;
        }
        if (arg == "--free") {
            options.rules.tournament = false;
        } else if (arg == "--keryo") {
            options.rules.variant = Variant::Keryo;
        } else if (arg == "--ascii") {
            options.style.unicode = false;
        } else if (arg == "--no-color") {
            options.style.color = false;
        } else if (arg == "--black" || arg == "--white") {
            const auto text = value();
            const auto seat = text ? parseSeat(*text) : std::nullopt;
            if (!seat) {
                std::cerr << "pairbreaker: " << arg << " expects human, easy, medium or hard\n";
                return 2;
            }
            options.seats[arg == "--black" ? 0 : 1] = *seat;
        } else if (arg == "--load") {
            const auto text = value();
            if (!text) {
                return 2;
            }
            options.load = std::string(*text);
        } else if (arg == "--size") {
            const auto text = value();
            const auto number = text ? parseNumber(*text) : std::nullopt;
            options.rules.size = number.value_or(0);
            if (!options.rules.valid()) {
                std::cerr << "pairbreaker: --size expects a number from " << kMinSize << " to "
                          << kMaxSize << '\n';
                return 2;
            }
        } else if (arg == "--think" || arg == "--delay" || arg == "--seed") {
            const auto text = value();
            const auto number = text ? parseNumber(*text) : std::nullopt;
            if (!number) {
                std::cerr << "pairbreaker: " << arg << " expects a non-negative number\n";
                return 2;
            }
            if (arg == "--think") {
                options.think = std::chrono::milliseconds(std::max(*number, 10));
            } else if (arg == "--delay") {
                options.delay = std::chrono::milliseconds(*number);
            } else {
                options.seed = static_cast<std::uint64_t>(*number);
            }
        } else {
            std::cerr << "pairbreaker: unknown option '" << arg << "'\n" << kUsage;
            return 2;
        }
    }
    return std::nullopt;
}

Level levelOf(Seat seat) {
    switch (seat) {
        case Seat::Easy:
            return Level::Easy;
        case Seat::Hard:
            return Level::Hard;
        case Seat::Human:
        case Seat::Medium:
            break;
    }
    return Level::Medium;
}

std::string seatName(Seat seat) {
    return seat == Seat::Human ? "human" : std::string(toString(seat)) + " bot";
}

class Session {
public:
    explicit Session(Options options)
        : options_(std::move(options)),
          game_(options_.rules),
          interactive_(cli::stdinIsTerminal() && cli::stdoutIsTerminal()) {
        if (!interactive_ && !cli::stdoutIsTerminal()) {
            options_.style.color = false;
        }
    }

    std::optional<std::string> load(const std::string& path) {
        const std::ifstream file(path);
        if (!file) {
            return message_ = "Cannot open " + path + ".";
        }
        std::stringstream text;
        text << file.rdbuf();
        const auto record = parseRecord(text.str());
        auto game = record ? replay(*record) : std::unexpected(record.error());
        if (!game) {
            return message_ = path + ": " + game.error();
        }
        game_ = std::move(*game);
        options_.seats = record->seats;
        options_.rules = record->rules;
        message_ = "Loaded " + path + ".";
        return std::nullopt;
    }

    int run() {
        while (true) {
            draw();
            if (game_.over()) {
                if (bothBots()) {
                    return 0;
                }
                if (!command(prompt("Game over. Type undo, new, save or quit: "))) {
                    return 0;
                }
                continue;
            }
            const Seat seat = options_.seats[indexOf(game_.toMove())];
            if (seat == Seat::Human) {
                const auto line = prompt(playerLabel(game_.toMove()) + " to move: ");
                if (!command(line)) {
                    return 0;
                }
            } else {
                botMove(seat);
            }
        }
    }

private:
    [[nodiscard]] bool bothBots() const {
        return options_.seats[0] != Seat::Human && options_.seats[1] != Seat::Human;
    }

    [[nodiscard]] std::optional<std::string> prompt(const std::string& text) const {
        std::cout << text << std::flush;
        std::string line;
        if (!std::getline(std::cin, line)) {
            std::cout << '\n';
            return std::nullopt;
        }
        if (!interactive_) {
            std::cout << line << '\n';
        }
        return line;
    }

    bool command(const std::optional<std::string>& input) {
        if (!input) {
            return false;
        }
        std::istringstream words(*input);
        std::string word;
        if (!(words >> word)) {
            message_.clear();
            return true;
        }
        std::string argument;
        words >> argument;

        if (word == "quit" || word == "exit" || word == "q") {
            return false;
        }
        if (word == "help" || word == "?") {
            message_ = std::string(kCommands);
        } else if (word == "undo" || word == "u") {
            undo();
        } else if (word == "hint") {
            const SearchResult hint = chooseMove(game_, {.level = Level::Hard,
                                                         .timeLimit = options_.think,
                                                         .depth = 0,
                                                         .seed = options_.seed});
            message_ = "Hint: " + toString(hint.move) + ".";
        } else if (word == "save") {
            save(argument.empty() ? std::string(kDefaultSave) : argument);
        } else if (word == "load") {
            if (argument.empty()) {
                message_ = "Usage: load FILE";
            } else {
                static_cast<void>(load(argument));
            }
        } else if (word == "new") {
            game_ = Game(options_.rules);
            message_ = "New game.";
        } else if (const auto point = parsePoint(word)) {
            place(*point);
        } else {
            message_ = "Unknown command '" + word + "'. Type help for the list.";
        }
        return true;
    }

    void place(Point point) {
        if (const MoveError error = game_.play(point); error != MoveError::None) {
            message_ = toString(point) + ": " + describe(error) + ".";
            return;
        }
        message_ = moveSummary();
    }

    void botMove(Seat seat) {
        if (interactive_ || bothBots()) {
            std::cout << playerLabel(game_.toMove()) << " is thinking..." << std::flush;
        }
        const auto started = std::chrono::steady_clock::now();
        const SearchResult result = chooseMove(game_, {.level = levelOf(seat),
                                                       .timeLimit = options_.think,
                                                       .depth = 0,
                                                       .seed = options_.seed});
        game_.play(result.move);
        message_ = moveSummary();

        if (bothBots() && options_.delay.count() > 0) {
            const auto spent = std::chrono::steady_clock::now() - started;
            if (spent < options_.delay) {
                std::this_thread::sleep_for(options_.delay - spent);
            }
        }
        if (interactive_ || bothBots()) {
            std::cout << '\n';
        }
    }

    void undo() {
        if (game_.history().empty()) {
            message_ = "Nothing to undo.";
            return;
        }
        do {
            game_.undo();
        } while (!game_.history().empty() &&
                 options_.seats[indexOf(game_.toMove())] != Seat::Human);
        message_ = "Move taken back.";
    }

    void save(const std::string& path) {
        std::ofstream file(path);
        file << serialize(recordOf(game_, options_.seats));
        message_ = file ? "Saved to " + path + "." : "Cannot write " + path + ".";
    }

    [[nodiscard]] std::string moveSummary() const {
        const Move& move = game_.history().back();
        std::string text = playerName(move.player) + " played " + toString(move.point);
        if (move.capturedCount > 0) {
            text += " and captured";
            for (const Point stone : move.capturedStones()) {
                text += ' ' + toString(stone);
            }
        }
        return text + '.';
    }

    [[nodiscard]] static std::string playerName(Player player) {
        return player == Player::Black ? "Black" : "White";
    }

    [[nodiscard]] std::string playerLabel(Player player) const {
        return playerName(player) + ' ' + cli::stoneSymbol(player, options_.style);
    }

    [[nodiscard]] std::string seatLabel(Player player) const {
        return seatName(options_.seats[indexOf(player)]);
    }

    void draw() {
        if (interactive_) {
            cli::clearScreen();
        }
        std::cout << '\n' << cli::renderBoard(game_, options_.style) << '\n';
        for (const Player player : {Player::Black, Player::White}) {
            std::cout << "  " << playerLabel(player) << "  " << seatLabel(player) << "  captures "
                      << game_.captures(player) << '/' << game_.rules().capturesToWin() << '\n';
        }
        std::cout << "  move " << game_.history().size() + 1
                  << (game_.rules().variant == Variant::Keryo ? ", keryo" : "")
                  << (game_.rules().tournament ? ", tournament rule" : ", free opening") << "\n\n";
        if (!message_.empty()) {
            std::cout << message_ << '\n';
        }
        if (game_.over()) {
            std::cout << result() << '\n';
        }
    }

    [[nodiscard]] std::string result() const {
        if (game_.outcome() == Outcome::Draw) {
            return "The board is full. Draw.";
        }
        const auto winner = game_.winner();
        if (!winner) {
            return {};
        }
        const std::string how =
            game_.outcome() == Outcome::FiveInRow ? "with five in a row" : "by captures";
        return playerName(*winner) + " wins " + how + '.';
    }

    Options options_;
    Game game_;
    bool interactive_;
    std::string message_ = "Type help for the list of commands.";
};

}  // namespace

int main(int argc, char** argv) {
    cli::prepareConsole();

    Options options;
    if (const auto code = parseOptions(argc, argv, options)) {
        return *code;
    }

    Session session(options);
    if (options.load) {
        if (const auto error = session.load(*options.load)) {
            std::cerr << "pairbreaker: " << *error << '\n';
            return 1;
        }
    }
    return session.run();
}
