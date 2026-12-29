#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "graphics/ShaderPackage.hpp"

namespace haylen::graphics {

// Reads the values that a stage hands to the next one from its SPIR-V, the code that every version of Vulkan takes.
class ShaderLocationsTest : public ::testing::Test {
  protected:
    // Vulkan and WebGL2 guarantee 60 components between the vertex and the fragment stage, 4 in each location.
    static constexpr std::uint32_t kGuaranteed = 15;

    static constexpr std::uint32_t kMagic = 0x07230203U;
    static constexpr std::size_t kHeaderWords = 5;

    [[nodiscard]] static bool isSpirv(std::span<const std::byte> code) {
        std::uint32_t magic = 0;
        if (code.size() >= sizeof(magic)) {
            std::memcpy(&magic, code.data(), sizeof(magic));
        }

        return magic == kMagic;
    }

    // The locations that a vertex stage writes or a fragment stage reads, one for each variable, since no value between the stages of the renderer is an array or a matrix.
    [[nodiscard]] static std::uint32_t countLocations(std::span<const std::byte> code) {
        constexpr std::uint32_t kEntryPoint = 15;
        constexpr std::uint32_t kVariable = 59;
        constexpr std::uint32_t kDecorate = 71;
        constexpr std::uint32_t kLocation = 30;
        constexpr std::uint32_t kInputClass = 1;
        constexpr std::uint32_t kOutputClass = 3;
        constexpr std::uint32_t kVertexModel = 0;

        std::vector<std::uint32_t> words(code.size() / sizeof(std::uint32_t));
        std::memcpy(words.data(), code.data(), words.size() * sizeof(std::uint32_t));

        bool vertex = false;
        std::unordered_set<std::uint32_t> located;
        std::unordered_map<std::uint32_t, std::uint32_t> classes;
        for (std::size_t at = kHeaderWords; at < words.size();) {
            const std::uint32_t length = words[at] >> 16U;
            const std::uint32_t operation = words[at] & 0xFFFFU;
            if (length == 0 || at + length > words.size()) {
                ADD_FAILURE() << "The SPIR-V of a stage is damaged.";
                return 0;
            }

            if (operation == kEntryPoint) {
                vertex = words[at + 1] == kVertexModel;
            } else if (operation == kDecorate && words[at + 2] == kLocation) {
                located.insert(words[at + 1]);
            } else if (operation == kVariable) {
                classes.emplace(words[at + 2], words[at + 3]);
            }

            at += length;
        }

        const std::uint32_t handed = vertex ? kOutputClass : kInputClass;
        return static_cast<std::uint32_t>(std::ranges::count_if(located, [&classes, handed](std::uint32_t variable) { return classes.contains(variable) && classes.at(variable) == handed; }));
    }
};

TEST_F(ShaderLocationsTest, HandsNoMoreBetweenTheStagesThanEveryGpuLinks) {
    const std::array<std::span<const std::uint8_t>, 16> packages{
        core::EmbeddedFiles::getSpriteShader(), core::EmbeddedFiles::getTextShader(), core::EmbeddedFiles::getMeshShader(), core::EmbeddedFiles::getBlendShader(), core::EmbeddedFiles::getCompositeShader(), core::EmbeddedFiles::getLightShader(), core::EmbeddedFiles::getMetaballShader(), core::EmbeddedFiles::getRecolorShader(), core::EmbeddedFiles::getEffectShader(), core::EmbeddedFiles::getShapeShader(), core::EmbeddedFiles::getBackdropShader(), core::EmbeddedFiles::getGlassShader(), core::EmbeddedFiles::getFilterShader(), core::EmbeddedFiles::getBoxShader(), core::EmbeddedFiles::getFieldShader(), core::EmbeddedFiles::getProgressiveShader(),
    };

    std::uint32_t most = 0;
    int stages = 0;
    for (const std::span<const std::uint8_t> bytes : packages) {
        const std::shared_ptr<const ShaderPackage> package = ShaderPackage::read({bytes.begin(), bytes.end()});
        for (std::size_t index = 0; index < package->getSources().size(); ++index) {
            const ShaderPackage::SourceBytes source = package->getSource(index);
            if (!isSpirv(source.code)) {
                continue;
            }

            const std::uint32_t locations = countLocations(source.code);
            EXPECT_LE(locations, kGuaranteed) << "A program of the package \"" << package->getName() << "\" hands " << locations << " locations from its vertex stage to its fragment stage, and a GPU links only " << kGuaranteed << " for certain. Leave out what the fragment stage does not read, or join small values in one vector.";
            most = std::max(most, locations);
            ++stages;
        }
    }

    if (stages == 0) {
        GTEST_SKIP() << "This build draws without Vulkan, so its packages hold no SPIR-V to read.";
    }

    EXPECT_GT(most, 0U);
}

} // namespace haylen::graphics
