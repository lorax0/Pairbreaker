#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "pairbreaker/ai.hpp"
#include "pairbreaker/game.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (size < 2) {
        return 0;
    }
    const pairbreaker::Rules rules{
        .variant =
            (data[0] & 1U) != 0 ? pairbreaker::Variant::Keryo : pairbreaker::Variant::Classic,
        .size = pairbreaker::kMinSize +
                data[0] / 2 % (pairbreaker::kMaxSize - pairbreaker::kMinSize + 1),
        .tournament = (data[0] & 2U) != 0,
    };
    pairbreaker::Game game(rules);
    std::size_t played = 0;
    for (std::size_t i = 1; i < size; ++i) {
        const pairbreaker::Point p{data[i] % pairbreaker::kMaxSize,
                                   data[i] / pairbreaker::kMaxSize % pairbreaker::kMaxSize};
        if (data[i] == 0xFF && game.undo()) {
            --played;
        } else if (game.play(p) == pairbreaker::MoveError::None) {
            ++played;
        }
        if (game.history().size() != played || game.board().stoneCount() +
                                                       game.captures(pairbreaker::Player::Black) +
                                                       game.captures(pairbreaker::Player::White) !=
                                                   static_cast<int>(played)) {
            std::abort();
        }
    }
    if (!game.over()) {
        const auto result =
            pairbreaker::chooseMove(game, {.level = pairbreaker::Level::Medium, .seed = 1});
        if (!game.isLegal(result.move)) {
            std::abort();
        }
    }
    return 0;
}
