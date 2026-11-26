#include <cstddef>
#include <cstdint>
#include <span>

#include "support/PhysicsQuery3DInputs.hpp"

// The entry point libFuzzer calls with each input it generates, which must either answer its query or fail with the sentence of a value that no query takes.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    static_cast<void>(haylen::test::PhysicsQuery3DInputs::run(std::span(data, size)));
    return 0;
}
