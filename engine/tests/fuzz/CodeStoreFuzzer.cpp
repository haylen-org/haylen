#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <span>
#include <vector>

#include "gpu/CodeStore.hpp"

// The entry point libFuzzer calls with each input it generates, which reads as the code that a device kept between runs. Bytes that hold no whole store give an empty one, and a store that reads writes bytes that read as the same store.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    constexpr std::size_t kNoLimit = std::numeric_limits<std::size_t>::max();
    const haylen::gpu::CodeStore store(std::as_bytes(std::span(data, size)));
    const std::vector<std::byte> written = store.toBytes(kNoLimit);
    if (haylen::gpu::CodeStore(written).toBytes(kNoLimit) != written) {
        std::abort();
    }

    return 0;
}
