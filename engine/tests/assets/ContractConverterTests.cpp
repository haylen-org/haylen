#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "ConvertersPlugin.h"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::assets {

// Plugins of every language make the files of a format load as an existing asset type through a converter of `haylen.assets.Types`, such as the plugin of C whose dots load as `texture` and whose shapes load as `model3d`.
class ContractConverterTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    // The three points of a triangle as a glTF buffer holds them.
    [[nodiscard]] static std::vector<std::uint8_t> points() {
        const std::array<float, 9> values{0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F};
        const auto raw = std::bit_cast<std::array<std::uint8_t, sizeof(values)>>(values);
        return {raw.begin(), raw.end()};
    }

    // The sentence of the failure of a load, or an empty text for a file that loads.
    [[nodiscard]] std::string explain(std::string_view path, const core::Json& options = core::Json::object()) {
        try {
            static_cast<void>(getAssets().load<graphics::Texture>("texture", path, options));
        } catch (const LoadError& failure) {
            return failure.what();
        }

        return {};
    }

    [[nodiscard]] Manager& getAssets() {
        return fixture.engine().getAssets();
    }

    void retire() {
        const HaylenObject converters = fixture.engine().findObject(core::Names::intern(TEST_CONVERTERS_SERVICE));
        static_cast<const TestConvertersTable*>(converters.table)->retire(converters.self);
    }

    test::EngineFixture fixture{{{"content/art/sign.dots", "#.#\n.#.\n"}, {"content/art/broken.dots", "?no image"}, {"content/models/tile.shape", "tile.bin\n"}}, nullptr, {.appPlugins = {{.id = "c-converters", .entry = &haylen_plugin_c_converters}}}};
};

// A converted file takes the options of its type and shares its cache, a changed file converts again in place, and once the converter left the loaded texture stays while a new load names the extension that lost it.
TEST_F(ContractConverterTest, AConvertedFileLoadsAsATextureAndReloadsInPlace) {
    fixture.frames(1);
    EXPECT_EQ(getAssets().getTypeForPath("art/sign.dots"), "texture");
    const auto sign = getAssets().load<graphics::Texture>("texture", "art/sign.dots", {{"filter", "nearest"}});
    EXPECT_EQ(sign.getWidth(), 3);
    EXPECT_EQ(sign.getHeight(), 2);

    fixture.package().setFile("content/art/sign.dots", bytes("####\n####\n####\n"));
    EXPECT_EQ(getAssets().reload("art/sign.dots"), (Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(sign.getWidth(), 4);
    EXPECT_EQ(sign.getHeight(), 3);

    // The texture that is loaded answers the loads of its own options, so the load that needs the converter names others.
    retire();
    EXPECT_EQ(sign.getWidth(), 4);
    const std::string refused = explain("art/sign.dots", {{"filter", "linear"}});
    EXPECT_NE(refused.find("needs the converter of \".dots\" files"), std::string::npos) << refused;
}

// The converted model names the file of its points beside itself, which comes from the folder of the source file and reloads the model when it changes.
TEST_F(ContractConverterTest, AConvertedModelReadsTheFilesBesideItsSource) {
    fixture.frames(1);
    fixture.package().setFile("content/models/tile.bin", points());
    const Handle<graphics3d::Model3D> loading = getAssets().loadAsync<graphics3d::Model3D>("model3d", "models/tile.shape");
    ASSERT_TRUE(fixture.frameUntil([&loading] { return loading.getState() != LoadState::Loading; }));
    ASSERT_EQ(loading.getError(), nullptr) << loading.getError()->what();
    EXPECT_EQ(loading.get().getMeshes().size(), 1U);
    EXPECT_EQ(getAssets().getDependencies("model3d", "models/tile.shape"), (std::vector<Manager::Use>{{.type = {}, .path = "models/tile.bin"}}));
    EXPECT_EQ(getAssets().reload("models/tile.bin"), (Manager::Reload{.inPlace = 1}));
}

// The reader of the type checks the converted bytes, and the sentence names the file of the app and the extension of the converter.
TEST_F(ContractConverterTest, BytesThatTheTypeRefusesNameTheFileAndTheConverter) {
    fixture.frames(1);
    const std::string refused = explain("art/broken.dots");
    EXPECT_NE(refused.find("The converter of \".dots\" files"), std::string::npos) << refused;
    EXPECT_NE(refused.find("\"art/broken.dots\""), std::string::npos) << refused;
}

// Of two converters of one extension the one added last answers, and the one before it answers again once it leaves.
TEST_F(ContractConverterTest, TheConverterAddedLastAnswersUntilItLeaves) {
    fixture.frames(1);
    // clang-format off
    core::Connection added = getAssets().addConverter("texture", {".dots"}, [](Manager::Request&) -> std::vector<std::uint8_t> {
        throw std::runtime_error("The second converter ran.");
    }, {});
    // clang-format on
    EXPECT_NE(explain("art/sign.dots").find("The second converter ran."), std::string::npos);

    added.disconnect();
    EXPECT_EQ(explain("art/sign.dots"), "");
}

} // namespace haylen::assets
