#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "graphics/ShaderPackage.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderPackageError.hpp"
#include "support/ShaderPackages.hpp"

namespace haylen::graphics {

// Reads each input as a shader package and as the plain index of one, whose index must read and check and whose every source must decode, or fail with the error of a package that the engine refuses.
class ShaderPackageFuzzer final {
  public:
    ShaderPackageFuzzer() = delete;

    static void run(std::span<const std::uint8_t> input) {
        read(input);

        // The index of a package is compressed, so changed bytes of a file rarely reach the tables inside it, while an input that is the index itself does.
        static const std::vector<std::uint8_t> small = test::ShaderPackages::write(test::ShaderPackages::small());
        read(test::ShaderPackages::withIndex(small, {input.begin(), input.end()}));
    }

  private:
    static void read(std::span<const std::uint8_t> bytes) {
        try {
            const Shader shader = Shader::parse(bytes, "fuzz.shader");
            const std::shared_ptr<const ShaderPackage> package = shader.getResource()->package;
            for (std::size_t source = 0; source < package->getSources().size(); ++source) {
                static_cast<void>(package->getSource(source));
            }
        } catch (const ShaderPackageError&) {}
    }
};

} // namespace haylen::graphics

// The entry point libFuzzer calls with each input it generates.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::graphics::ShaderPackageFuzzer::run({data, size});
    return 0;
}
