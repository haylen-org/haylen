#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>

#include "graphics/ShaderPackage.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderPackageError.hpp"

// The entry point libFuzzer calls with each input it generates, which reads as a shader package, whose index must read and check and whose every source must decode, or fail with the error of a package that it refuses.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    try {
        const haylen::graphics::Shader shader = haylen::graphics::Shader::parse(std::span<const std::uint8_t>(data, size), "fuzz.shader");
        const std::shared_ptr<const haylen::graphics::ShaderPackage> package = shader.getResource()->package;
        for (std::size_t source = 0; source < package->getSources().size(); ++source) {
            static_cast<void>(package->getSource(source));
        }
    } catch (const haylen::graphics::ShaderPackageError&) {}
    return 0;
}
