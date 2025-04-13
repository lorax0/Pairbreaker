#include "pairbreaker/ai.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdlib>
#include <limits>
#include <random>
#include <span>
#include <vector>

namespace pairbreaker {

namespace {

constexpr std::array<int, 6> kWindow{0, 2, 24, 300, 4'000, 200'000};
constexpr std::array<int, 5> kCaptured{0, 250, 600, 1'400, 4'000};
constexpr std::array<int, 4> kThreat{0, 0, 90, 120};

constexpr int kInfinity = kWinScore + 1;
constexpr int kWindowLength = 5;
constexpr int kSegmentKinds = 3;
constexpr std::size_t kTableBits = 18;

struct Profile {
    int maxDepth;
    int rootWidth;
    int width;
    int noise;
    bool timed;
    bool vcf;
};

constexpr Profile profileOf(Level level) {
    switch (level) {
        case Level::Easy:
            return {.maxDepth = 1,
                    .rootWidth = 8,
                    .width = 8,
                    .noise = 1'500,
                    .timed = false,
                    .vcf = false};
        case Level::Medium:
            return {.maxDepth = 2,
                    .rootWidth = 14,
                    .width = 10,
                    .noise = 60,
                    .timed = false,
                    .vcf = false};
        case Level::Hard:
            return {.maxDepth = 14,
                    .rootWidth = 24,
                    .width = 10,
                    .noise = 0,
                    .timed = true,
                    .vcf = true};
        case Level::Random:
            break;
    }
    return {.maxDepth = 0, .rootWidth = 0, .width = 0, .noise = 0, .timed = false, .vcf = false};
}

constexpr Profile withDepth(Profile profile, int depth) {
    if (depth > 0) {
        profile.maxDepth = depth;
        profile.timed = false;
    }
    return profile;
}

std::uint64_t splitmix(std::uint64_t& state) {
    std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31U);
}

struct ZobristKeys {
    std::array<std::array<std::uint64_t, 2>, kCellCount> stones{};
    std::array<std::array<std::uint64_t, 32>, 2> captures{};
    std::uint64_t whiteToMove = 0;
};

const ZobristKeys& zobristKeys() {
    static const ZobristKeys keys = [] {
        ZobristKeys k;
        std::uint64_t state = 0x5045'4E54'4531'3233ULL;
        for (auto& cell : k.stones) {
            cell = {splitmix(state), splitmix(state)};
        }
        for (auto& side : k.captures) {
            for (auto& key : side) {
                key = splitmix(state);
            }
        }
        k.whiteToMove = splitmix(state);
        return k;
    }();
    return keys;
}

std::uint64_t stoneKey(Point p, Stone stone) {
    return zobristKeys().stones[Board::slot(p)][stone == Stone::Black ? 0 : 1];
}

std::uint64_t captureKey(Player player, int stones) {
    return zobristKeys().captures[indexOf(player)][static_cast<std::size_t>(std::min(stones, 31))];
}

int signOf(Stone stone) {
    switch (stone) {
        case Stone::Black:
            return 1;
        case Stone::White:
            return -1;
        case Stone::Empty:
            break;
    }
    return 0;
}

int windowValue(const Board& board, Point start, Point axis) {
    int black = 0;
    int white = 0;
    for (int i = 0; i < kWindowLength; ++i) {
        const Stone stone = board.at(start + i * axis);
        black += static_cast<int>(stone == Stone::Black);
        white += static_cast<int>(stone == Stone::White);
    }
    if (black > 0 && white > 0) {
        return 0;
    }
    return kWindow[static_cast<std::size_t>(black)] - kWindow[static_cast<std::size_t>(white)];
}

int threatValue(const Board& board, Point start, Point axis, int stones) {
    const Stone first = board.at(start);
    const Stone last = board.at(start + (stones + 1) * axis);
    const Stone inner = board.at(start + axis);
    if (inner == Stone::Empty) {
        return 0;
    }
    for (int i = 2; i <= stones; ++i) {
        if (board.at(start + i * axis) != inner) {
            return 0;
        }
    }
    const bool leftOpen = first == Stone::Empty && last != Stone::Empty && last != inner;
    const bool rightOpen = last == Stone::Empty && first != Stone::Empty && first != inner;
    return leftOpen || rightOpen ? -signOf(inner) * kThreat[static_cast<std::size_t>(stones)] : 0;
}

int segmentLength(int kind) {
    return kind == 0 ? kWindowLength : kind + 3;
}

template <typename Visit>
void forEachSegment(const Board& board, Point p, Point axis, int length, Visit&& visit) {
    for (int k = 0; k < length; ++k) {
        const Point start = p - k * axis;
        if (board.contains(start) && board.contains(start + (length - 1) * axis)) {
            visit(start);
        }
    }
}

int segmentValue(const Board& board, int kind, Point start, Point axis) {
    return kind == 0 ? windowValue(board, start, axis) : threatValue(board, start, axis, kind + 1);
}

int localScore(const Board& board, int longestCapture, std::span<const Point> points) {
    std::array<int, std::size_t{25} * 4 * 14> keys{};
    std::size_t count = 0;
    const int kinds = longestCapture;
    for (const Point p : points) {
        for (std::size_t axis = 0; axis < kAxes.size(); ++axis) {
            for (int kind = 0; kind < kinds; ++kind) {
                forEachSegment(board, p, kAxes[axis], segmentLength(kind), [&](Point start) {
                    const int id = static_cast<int>(axis) * kSegmentKinds + kind;
                    keys[count++] = id * kCellCount + Board::index(start);
                });
            }
        }
    }
    std::sort(keys.begin(), keys.begin() + static_cast<std::ptrdiff_t>(count));
    const auto unique = std::ranges::unique(std::span(keys).first(count));
    const std::span<const int> segments(keys.data(), count - unique.size());

    int score = 0;
    for (const int key : segments) {
        const int id = key / kCellCount;
        const Point start = Board::point(key % kCellCount);
        score += segmentValue(board, id % kSegmentKinds, start,
                              kAxes[static_cast<std::size_t>(id / kSegmentKinds)]);
    }
    return score;
}

int fullScore(const Board& board, int longestCapture) {
    int score = 0;
    for (int i = 0; i < kCellCount; ++i) {
        const Point start = Board::point(i);
        if (!board.contains(start)) {
            continue;
        }
        for (const Point axis : kAxes) {
            for (int kind = 0; kind < longestCapture; ++kind) {
                if (board.contains(start + (segmentLength(kind) - 1) * axis)) {
                    score += segmentValue(board, kind, start, axis);
                }
            }
        }
    }
    return score;
}

int captureValue(int stones, int goal) {
    const int step = std::min(stones * 5 / goal, 4);
    return kCaptured[static_cast<std::size_t>(step)] + stones * 15;
}

int captureScore(const Game& game) {
    const int goal = game.rules().capturesToWin();
    return captureValue(game.captures(Player::Black), goal) -
           captureValue(game.captures(Player::White), goal);
}

enum class Bound : std::uint8_t { Exact, Lower, Upper };

struct Entry {
    std::uint64_t key = 0;
    std::int32_t score = 0;
    std::int16_t move = -1;
    std::int8_t depth = -1;
    Bound bound = Bound::Exact;
};

int toTable(int score, int ply) {
    if (score >= kWinThreshold) {
        return score + ply;
    }
    if (score <= -kWinThreshold) {
        return score - ply;
    }
    return score;
}

int fromTable(int score, int ply) {
    if (score >= kWinThreshold) {
        return score - ply;
    }
    if (score <= -kWinThreshold) {
        return score + ply;
    }
    return score;
}

struct Candidate {
    Point point;
    int order = 0;
};

struct Undo {
    int delta;
    std::uint64_t hash;
};

class Searcher {
public:
    Searcher(const Game& game, const SearchOptions& options)
        : game_(game),
          profile_(withDepth(profileOf(options.level), options.depth)),
          useTable_(options.transpositions),
          useVcf_(options.vcf && profile_.vcf),
          score_(fullScore(game.board(), game.rules().longestCapture())),
          hash_(zobrist(game)),
          rng_(options.seed != 0 ? options.seed : std::random_device{}()),
          deadline_(std::chrono::steady_clock::now() + options.timeLimit),
          random_(options.level == Level::Random) {
        if (useTable_ && !random_) {
            table_.resize(std::size_t{1} << kTableBits);
        }
    }

    SearchResult run() {
        if (random_) {
            const auto moves = candidates(std::numeric_limits<int>::max(), std::nullopt);
            std::uniform_int_distribution<std::size_t> pick(0, moves.size() - 1);
            return {.move = moves[pick(rng_)].point};
        }

        std::vector<Candidate> root = candidates(profile_.rootWidth, std::nullopt);
        SearchResult result{.move = root.front().point};
        if (root.size() == 1) {
            return result;
        }
        for (const Candidate& candidate : root) {
            if (game_.winsAt(candidate.point, game_.toMove())) {
                return {.move = candidate.point, .score = kWinScore - 1, .depth = 1};
            }
        }

        if (useVcf_ && game_.history().size() >= 4) {
            std::vector<Point> line;
            if (vcf(8, line, 30'000)) {
                const int plies = static_cast<int>(line.size()) * 2 - 1;
                return {.move = line.front(),
                        .score = kWinScore - plies,
                        .depth = plies,
                        .nodes = nodes_,
                        .forced = true};
            }
        }

        std::vector<int> noise(root.size(), 0);
        if (profile_.noise > 0) {
            std::uniform_int_distribution<int> spread(0, profile_.noise);
            std::ranges::generate(noise, [&] { return spread(rng_); });
        }

        for (int depth = 1; depth <= profile_.maxDepth; ++depth) {
            int alpha = -kInfinity;
            std::size_t bestIndex = 0;
            for (std::size_t i = 0; i < root.size(); ++i) {
                int score =
                    scoreMove(root[i].point, depth, profile_.noise > 0 ? -kInfinity : alpha);
                if (aborted_) {
                    break;
                }
                if (std::abs(score) < kWinThreshold) {
                    score += noise[i];
                }
                if (score > alpha) {
                    alpha = score;
                    bestIndex = i;
                }
            }
            if (aborted_ && depth > 1) {
                break;
            }
            result.move = root[bestIndex].point;
            result.score = alpha;
            result.depth = depth;
            if (aborted_ || std::abs(alpha) >= kWinThreshold) {
                break;
            }
            std::rotate(root.begin(), root.begin() + static_cast<std::ptrdiff_t>(bestIndex),
                        root.begin() + static_cast<std::ptrdiff_t>(bestIndex) + 1);
            std::rotate(noise.begin(), noise.begin() + static_cast<std::ptrdiff_t>(bestIndex),
                        noise.begin() + static_cast<std::ptrdiff_t>(bestIndex) + 1);
        }
        result.nodes = nodes_;
        result.tableHits = tableHits_;
        return result;
    }

    std::optional<std::vector<Point>> runVcf(int maxDepth, std::uint64_t nodeLimit) {
        std::vector<Point> line;
        if (vcf(maxDepth, line, nodeLimit)) {
            return line;
        }
        return std::nullopt;
    }

private:
    [[nodiscard]] int staticEval() const {
        const int score = score_ + captureScore(game_);
        return game_.toMove() == Player::Black ? score : -score;
    }

    int scoreMove(Point move, int depth, int alpha) {
        make(move);
        int score = 0;
        if (game_.over()) {
            score = game_.winner() ? kWinScore - 1 : 0;
        } else {
            score = -negamax(depth - 1, -kInfinity, -alpha, 1);
        }
        unmake();
        return score;
    }

    int negamax(int depth, int alpha, int beta, int ply) {
        ++nodes_;
        if (profile_.timed && (nodes_ & 63U) == 0 && std::chrono::steady_clock::now() > deadline_) {
            aborted_ = true;
        }
        if (aborted_) {
            return 0;
        }
        if (depth == 0) {
            return staticEval();
        }

        const int alphaBefore = alpha;
        std::optional<Point> tableMove;
        Entry* entry = nullptr;
        if (useTable_) {
            entry = &table_[hash_ & ((std::size_t{1} << kTableBits) - 1)];
            if (entry->key == hash_) {
                if (entry->move >= 0) {
                    tableMove = Board::point(entry->move);
                }
                if (entry->depth >= depth) {
                    const int stored = fromTable(entry->score, ply);
                    if (entry->bound == Bound::Exact) {
                        ++tableHits_;
                        return stored;
                    }
                    if (entry->bound == Bound::Lower) {
                        alpha = std::max(alpha, stored);
                    } else {
                        beta = std::min(beta, stored);
                    }
                    if (alpha >= beta) {
                        ++tableHits_;
                        return stored;
                    }
                }
            }
        }

        const std::vector<Candidate> moves = candidates(profile_.width, tableMove);
        if (moves.empty()) {
            return 0;
        }

        int best = -kInfinity;
        Point bestMove = moves.front().point;
        for (const Candidate& candidate : moves) {
            make(candidate.point);
            int score = 0;
            if (game_.over()) {
                score = game_.winner() ? kWinScore - ply - 1 : 0;
            } else {
                score = -negamax(depth - 1, -beta, -alpha, ply + 1);
            }
            unmake();
            if (aborted_) {
                return 0;
            }
            if (score > best) {
                best = score;
                bestMove = candidate.point;
            }
            alpha = std::max(alpha, score);
            if (alpha >= beta) {
                break;
            }
        }

        if (entry != nullptr && (entry->key != hash_ || entry->depth <= depth)) {
            entry->key = hash_;
            entry->score = toTable(best, ply);
            entry->depth = static_cast<std::int8_t>(depth);
            entry->move = static_cast<std::int16_t>(Board::index(bestMove));
            entry->bound = Bound::Exact;
            if (best <= alphaBefore) {
                entry->bound = Bound::Upper;
            } else if (best >= beta) {
                entry->bound = Bound::Lower;
            }
        }
        return best;
    }

    void make(Point p) {
        const Board before = game_.board();
        const Player mover = game_.toMove();
        const int capturedBefore = game_.captures(mover);
        game_.play(p);
        const Move& move = game_.history().back();

        std::array<Point, 25> touched{};
        touched[0] = p;
        std::ranges::copy(move.capturedStones(), touched.begin() + 1);
        const std::span<const Point> changed(touched.data(), 1U + move.capturedCount);
        const int longest = game_.rules().longestCapture();
        const int delta =
            localScore(game_.board(), longest, changed) - localScore(before, longest, changed);

        std::uint64_t hash = hash_ ^ zobristKeys().whiteToMove ^ stoneKey(p, stoneOf(mover));
        for (const Point stone : move.capturedStones()) {
            hash ^= stoneKey(stone, stoneOf(opponent(mover)));
        }
        hash ^= captureKey(mover, capturedBefore) ^ captureKey(mover, game_.captures(mover));

        undo_.push_back({delta, hash_});
        score_ += delta;
        hash_ = hash;
        assert((undo_.size() % 16 != 0 ||
                (score_ == fullScore(game_.board(), longest) && hash_ == zobrist(game_))) &&
               "incremental state drifted");
    }

    void unmake() {
        game_.undo();
        score_ -= undo_.back().delta;
        hash_ = undo_.back().hash;
        undo_.pop_back();
    }

    [[nodiscard]] std::vector<Point> nearby(int radius) const {
        const Board& board = game_.board();
        std::vector<Point> points;
        std::array<bool, kCellCount> seen{};
        for (int i = 0; i < kCellCount; ++i) {
            const Point stone = Board::point(i);
            if (!board.contains(stone) || board.at(stone) == Stone::Empty) {
                continue;
            }
            for (int dy = -radius; dy <= radius; ++dy) {
                for (int dx = -radius; dx <= radius; ++dx) {
                    const Point p = stone + Point{dx, dy};
                    if (board.contains(p) && !seen[Board::slot(p)]) {
                        seen[Board::slot(p)] = true;
                        if (game_.isLegal(p)) {
                            points.push_back(p);
                        }
                    }
                }
            }
        }
        return points;
    }

    std::vector<Candidate> candidates(int width, std::optional<Point> first) {
        std::vector<Candidate> moves;
        const Board& board = game_.board();

        if (board.stoneCount() == 0) {
            if (game_.isLegal(board.center())) {
                moves.push_back({board.center(), 0});
            }
        } else {
            for (const Point p : nearby(2)) {
                moves.push_back({p, orderScore(p)});
            }
        }

        if (moves.empty()) {
            for (int i = 0; i < kCellCount; ++i) {
                const Point p = Board::point(i);
                if (board.contains(p) && distance(p, board.center()) <= 4 && game_.isLegal(p)) {
                    moves.push_back({p, orderScore(p)});
                }
            }
        }

        std::ranges::stable_sort(moves, std::greater{}, &Candidate::order);
        if (static_cast<int>(moves.size()) > width) {
            moves.resize(static_cast<std::size_t>(width));
        }
        if (first && game_.isLegal(*first)) {
            std::erase_if(moves, [&](const Candidate& c) { return c.point == *first; });
            moves.insert(moves.begin(), {*first, 0});
        }
        return moves;
    }

    [[nodiscard]] int orderScore(Point p) const {
        const Board& board = game_.board();
        const Player me = game_.toMove();
        const Stone own = stoneOf(me);
        const Stone enemy = stoneOf(opponent(me));
        int attack = 0;
        int defense = 0;

        for (const Point axis : kAxes) {
            forEachSegment(board, p, axis, kWindowLength, [&](Point start) {
                int mine = 0;
                int theirs = 0;
                for (int i = 0; i < kWindowLength; ++i) {
                    const Stone stone = board.at(start + i * axis);
                    mine += static_cast<int>(stone == own);
                    theirs += static_cast<int>(stone == enemy);
                }
                if (theirs == 0) {
                    attack += kWindow[static_cast<std::size_t>(mine) + 1] -
                              kWindow[static_cast<std::size_t>(mine)];
                }
                if (mine == 0) {
                    defense += kWindow[static_cast<std::size_t>(theirs) + 1] -
                               kWindow[static_cast<std::size_t>(theirs)];
                }
            });
        }

        const int goal = game_.rules().capturesToWin();
        if (const int taken = game_.capturesAt(p, me); taken > 0) {
            const int before = game_.captures(me);
            attack += before + taken >= goal
                          ? kWindow[5]
                          : 2 * (captureValue(before + taken, goal) - captureValue(before, goal));
        }
        if (const int lost = game_.capturesAt(p, opponent(me)); lost > 0) {
            const int before = game_.captures(opponent(me));
            defense += before + lost >= goal
                           ? kWindow[5]
                           : captureValue(before + lost, goal) - captureValue(before, goal);
        }
        return attack + attack / 4 + defense;
    }

    [[nodiscard]] std::vector<Point> winPoints(Player who) const {
        std::vector<Point> points;
        for (const Point p : nearby(1)) {
            if (game_.winsAt(p, who)) {
                points.push_back(p);
            }
        }
        return points;
    }

    [[nodiscard]] bool buildsFour(Point p, Player who) const {
        const Board& board = game_.board();
        const Stone own = stoneOf(who);
        for (const Point axis : kAxes) {
            bool found = false;
            forEachSegment(board, p, axis, kWindowLength, [&](Point start) {
                int mine = 0;
                for (int i = 0; i < kWindowLength; ++i) {
                    const Stone stone = board.at(start + i * axis);
                    if (stone != Stone::Empty && stone != own) {
                        return;
                    }
                    mine += static_cast<int>(stone == own);
                }
                found = found || mine == 3;
            });
            if (found) {
                return true;
            }
        }
        return false;
    }

    bool vcf(int depth, std::vector<Point>& line, std::uint64_t nodeLimit) {
        if (++nodes_ > nodeLimit) {
            return false;
        }
        const Player me = game_.toMove();
        const Player them = opponent(me);

        if (const auto wins = winPoints(me); !wins.empty()) {
            line.push_back(wins.front());
            return true;
        }
        if (depth == 0 || !winPoints(them).empty()) {
            return false;
        }

        const int goal = game_.rules().capturesToWin();
        const bool captureThreats = game_.captures(me) + game_.rules().longestCapture() * 2 >= goal;

        struct Threat {
            Point move;
            std::size_t wins;
        };
        std::vector<Threat> threats;
        for (const Point p : nearby(2)) {
            if (!buildsFour(p, me) && !captureThreats) {
                continue;
            }
            game_.play(p);
            if (!game_.over()) {
                if (const auto wins = winPoints(me); !wins.empty()) {
                    threats.push_back({p, wins.size()});
                }
            }
            game_.undo();
        }
        std::ranges::stable_sort(threats, std::greater{}, &Threat::wins);

        for (const Threat& threat : threats) {
            game_.play(threat.move);
            std::vector<Point> defenses = winPoints(me);
            bool refuted = !winPoints(them).empty();
            if (!refuted) {
                for (const Point p : nearby(1)) {
                    if (game_.capturesAt(p, them) > 0 &&
                        std::ranges::find(defenses, p) == defenses.end()) {
                        defenses.push_back(p);
                    }
                }
            }
            std::vector<Point> rest;
            for (const Point defense : defenses) {
                if (refuted) {
                    break;
                }
                if (!game_.isLegal(defense)) {
                    continue;
                }
                game_.play(defense);
                std::vector<Point> continuation;
                refuted = game_.over() || !vcf(depth - 1, continuation, nodeLimit);
                if (!refuted && rest.empty()) {
                    rest = std::move(continuation);
                }
                game_.undo();
            }
            game_.undo();
            if (!refuted) {
                line.push_back(threat.move);
                line.insert(line.end(), rest.begin(), rest.end());
                return true;
            }
            if (nodes_ > nodeLimit) {
                return false;
            }
        }
        return false;
    }

    Game game_;
    Profile profile_;
    bool useTable_;
    bool useVcf_;
    int score_;
    std::uint64_t hash_;
    std::vector<Undo> undo_;
    std::vector<Entry> table_;
    std::mt19937_64 rng_;
    std::chrono::steady_clock::time_point deadline_;
    std::uint64_t nodes_ = 0;
    std::uint64_t tableHits_ = 0;
    bool aborted_ = false;
    bool random_;
};

}  // namespace

std::uint64_t zobrist(const Game& game) {
    std::uint64_t hash = game.toMove() == Player::White ? zobristKeys().whiteToMove : 0;
    const Board& board = game.board();
    for (int i = 0; i < kCellCount; ++i) {
        const Point p = Board::point(i);
        if (board.contains(p) && board.at(p) != Stone::Empty) {
            hash ^= stoneKey(p, board.at(p));
        }
    }
    hash ^= captureKey(Player::Black, game.captures(Player::Black));
    hash ^= captureKey(Player::White, game.captures(Player::White));
    return hash;
}

SearchResult chooseMove(const Game& game, const SearchOptions& options) {
    return Searcher(game, options).run();
}

std::optional<std::vector<Point>> findVcf(const Game& game, int maxDepth, std::uint64_t nodeLimit) {
    return Searcher(game, {.level = Level::Hard, .transpositions = false})
        .runVcf(maxDepth, nodeLimit);
}

int evaluate(const Game& game) {
    const int score = fullScore(game.board(), game.rules().longestCapture()) + captureScore(game);
    return game.toMove() == Player::Black ? score : -score;
}

}  // namespace pairbreaker
