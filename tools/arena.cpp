#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <exception>
#include <iostream>
#include <mutex>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "pairbreaker/ai.hpp"

namespace {

using namespace pairbreaker;

constexpr std::string_view kUsage = R"(Usage: pairbreaker-arena [options]

Plays the bot levels against each other and prints the results with Elo ratings.

Options:
  --games N      games per pairing, half with each colour (default: 20)
  --think MS     time per move for the hard bot (default: 200)
  --threads N    games played at once (default: number of cores)
  --keryo        Keryo rules
  --size N       board size (default: 19)
  --seed N       base seed (default: 1)
)";

struct Bot {
    std::string name;
    SearchOptions options;
};

struct Pairing {
    std::size_t a;
    std::size_t b;
    int winsA = 0;
    int winsB = 0;
    int draws = 0;
};

struct Job {
    std::size_t pairing;
    bool aIsBlack;
    std::uint64_t seed;
};

std::optional<int> number(std::string_view text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value <= 0) {
        return std::nullopt;
    }
    return value;
}

std::optional<Player> playGame(const Rules& rules, const Bot& black, const Bot& white,
                               std::uint64_t seed) {
    Game game(rules);
    while (!game.over()) {
        const Bot& bot = game.toMove() == Player::Black ? black : white;
        SearchOptions options = bot.options;
        options.seed = seed + game.history().size();
        game.play(chooseMove(game, options).move);
    }
    return game.winner();
}

std::vector<double> eloRatings(std::size_t players, const std::vector<Pairing>& pairings) {
    std::vector<double> rating(players, 0.0);
    for (int iteration = 0; iteration < 20'000; ++iteration) {
        std::vector<double> gradient(players, 0.0);
        for (const Pairing& p : pairings) {
            const double games = p.winsA + p.winsB + p.draws + 1.0;
            const double score = p.winsA + 0.5 * (p.draws + 1.0);
            const double expected =
                games / (1.0 + std::pow(10.0, (rating[p.b] - rating[p.a]) / 400.0));
            gradient[p.a] += score - expected;
            gradient[p.b] -= score - expected;
        }
        for (std::size_t i = 0; i < players; ++i) {
            rating[i] += gradient[i];
        }
    }
    const double anchor = rating.front();
    for (double& r : rating) {
        r -= anchor;
    }
    return rating;
}

int run(int argc, char** argv) {
    int games = 20;
    int think = 200;
    unsigned threads = std::max(1U, std::thread::hardware_concurrency());
    std::uint64_t seed = 1;
    Rules rules;

    const std::vector<std::string_view> args(argv + 1, argv + argc);
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg = args[i];
        if (arg == "-h" || arg == "--help") {
            std::cout << kUsage;
            return 0;
        }
        if (arg == "--keryo") {
            rules.variant = Variant::Keryo;
            continue;
        }
        const auto value = i + 1 < args.size() ? number(args[++i]) : std::nullopt;
        if (!value) {
            std::cerr << "pairbreaker-arena: " << arg << " needs a positive number\n" << kUsage;
            return 2;
        }
        if (arg == "--games") {
            games = *value;
        } else if (arg == "--think") {
            think = *value;
        } else if (arg == "--threads") {
            threads = static_cast<unsigned>(*value);
        } else if (arg == "--size") {
            rules.size = *value;
        } else if (arg == "--seed") {
            seed = static_cast<std::uint64_t>(*value);
        } else {
            std::cerr << "pairbreaker-arena: unknown option '" << arg << "'\n" << kUsage;
            return 2;
        }
    }
    if (!rules.valid()) {
        std::cerr << "pairbreaker-arena: board size must be between " << kMinSize << " and "
                  << kMaxSize << '\n';
        return 2;
    }

    const auto limit = std::chrono::milliseconds(think);
    const std::vector<Bot> bots{
        {"random", {.level = Level::Random}},
        {"easy", {.level = Level::Easy}},
        {"medium", {.level = Level::Medium}},
        {"hard", {.level = Level::Hard, .timeLimit = limit}},
    };

    std::vector<Pairing> pairings;
    for (std::size_t a = 0; a < bots.size(); ++a) {
        for (std::size_t b = a + 1; b < bots.size(); ++b) {
            pairings.push_back({.a = a, .b = b});
        }
    }
    std::vector<Job> jobs;
    for (std::size_t p = 0; p < pairings.size(); ++p) {
        for (int g = 0; g < games; ++g) {
            jobs.push_back(
                {p, g % 2 == 0, seed * 1'000'003 + p * 10'007 + static_cast<unsigned>(g)});
        }
    }

    std::atomic<std::size_t> next = 0;
    std::atomic<std::size_t> done = 0;
    std::mutex lock;
    const auto worker = [&] {
        for (std::size_t i = next++; i < jobs.size(); i = next++) {
            const Job& job = jobs[i];
            Pairing& pairing = pairings[job.pairing];
            const Bot& a = bots[pairing.a];
            const Bot& b = bots[pairing.b];
            const auto winner =
                job.aIsBlack ? playGame(rules, a, b, job.seed) : playGame(rules, b, a, job.seed);
            const std::scoped_lock guard(lock);
            if (!winner) {
                ++pairing.draws;
            } else if ((*winner == Player::Black) == job.aIsBlack) {
                ++pairing.winsA;
            } else {
                ++pairing.winsB;
            }
            std::print(stderr, "\r{}/{} games", ++done, jobs.size());
        }
    };
    std::vector<std::jthread> pool;
    pool.reserve(threads);
    for (unsigned t = 0; t < threads; ++t) {
        pool.emplace_back(worker);
    }
    pool.clear();
    std::println(stderr, "");

    std::println("| Pairing | Wins | Draws | Losses |\n|---|---|---|---|");
    for (const Pairing& p : pairings) {
        std::println("| {} vs {} | {} | {} | {} |", bots[p.a].name, bots[p.b].name, p.winsA,
                     p.draws, p.winsB);
    }

    const std::vector<double> rating = eloRatings(bots.size(), pairings);
    std::println("\n| Bot | Elo |\n|---|---|");
    for (std::size_t i = 0; i < bots.size(); ++i) {
        std::println("| {} | {:.0f} |", bots[i].name, std::round(rating[i]));
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "pairbreaker-arena: " << error.what() << '\n';
        return 1;
    }
}
