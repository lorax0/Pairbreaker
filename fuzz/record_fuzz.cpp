#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string_view>

#include "pairbreaker/record.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::string_view text(reinterpret_cast<const char*>(data), size);
    const auto record = pairbreaker::parseRecord(text);
    if (!record) {
        return 0;
    }
    const auto again = pairbreaker::parseRecord(pairbreaker::serialize(*record));
    if (!again || *again != *record) {
        std::abort();
    }
    if (const auto game = pairbreaker::replay(*record)) {
        if (pairbreaker::recordOf(*game, record->seats) != *record) {
            std::abort();
        }
    }
    return 0;
}
