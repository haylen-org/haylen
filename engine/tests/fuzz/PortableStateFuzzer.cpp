#include <cstddef>
#include <cstdint>
#include <span>

#include "support/PortableStates3D.hpp"

// The entry point libFuzzer calls with each input it generates, which damages the portable state of the world of `test::PortableStates3D` or stands for a state of its own, so the inputs reach every check of the reader and of the bodies and joints that the world holds. A world may refuse a state only as one that it does not take.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    static haylen::test::PortableStates3D& scene = *new haylen::test::PortableStates3D();
    static_cast<void>(scene.restore(haylen::test::PortableStates3D::damage(std::span(data, size))));
    return 0;
}
