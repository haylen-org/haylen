#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/VertexAnimationData3D.hpp"

// The entry point libFuzzer calls with each input it generates, which reads as a file of a vertex animation. The reader may refuse a file only as one that is damaged, and an animation that reads gives every vertex of every clip and writes a file that reads as the same animation.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    using haylen::graphics3d::VertexAnimationData3D;
    VertexAnimationData3D animation;
    try {
        animation = VertexAnimationData3D::decode({data, size}, "fuzz.vertexanimation");
    } catch (const std::runtime_error&) {
        return 0;
    }

    for (std::size_t clip = 0; clip < animation.getClips().size(); ++clip) {
        for (std::size_t vertex = 0; vertex < animation.getMesh().getVertexCount(); ++vertex) {
            static_cast<void>(animation.sample(clip, 0.25F, vertex));
        }
    }

    const std::vector<std::uint8_t> written = animation.encode();
    if (VertexAnimationData3D::decode(written, "fuzz.vertexanimation").encode() != written) {
        std::abort();
    }

    return 0;
}
