#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderSettings3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::graphics3d {

class RenderSettings3DTest : public ::testing::Test {
  protected:
    // Reads a `graphics3d` section of `haylen.json`.
    [[nodiscard]] static RenderSettings3D read(const char* text) {
        const core::Json section = core::Json::parse(text);
        return RenderSettings3D::readSection(core::JsonReader::fromSection(section, "haylen.json", "graphics3d"));
    }

    // Returns the message that refuses the section, or an empty text when the section is valid.
    [[nodiscard]] static std::string refusal(const char* section) {
        try {
            static_cast<void>(read(section));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }
};

TEST_F(RenderSettings3DTest, StartsTheCameraFromTheQualityAndThenFromEachKey) {
    const RenderSettings3D settings = read(R"({"features": ["shadows"], "quality": "low", "antialiasing": "smaa", "toneMapping": "aces"})");
    EXPECT_TRUE(settings.features.has("shadows"));
    EXPECT_EQ(settings.camera.antialiasing, "smaa");
    EXPECT_EQ(settings.camera.samples, std::optional<int>(1));
    EXPECT_FLOAT_EQ(settings.camera.resolutionScale, 0.75F);
    EXPECT_EQ(settings.camera.post.toneMapping, "aces");
    EXPECT_EQ(settings.lights, RenderSettings3D::kDefaultLights);
    EXPECT_EQ(read(R"({"lights": 64})").lights, 64U);
    EXPECT_EQ(settings.decalTextureSize, RenderSettings3D::kDefaultDecalTextureSize);
    EXPECT_EQ(read(R"({"decalTextureSize": 1024})").decalTextureSize, 1024);

    const RenderSettings3D high = read(R"({"quality": "high", "antialiasing": null, "samples": 4, "resolutionScale": 2, "upscaling": "sharp", "sharpness": 0.25})");
    EXPECT_TRUE(high.camera.antialiasing.empty());
    EXPECT_EQ(high.camera.samples, std::optional<int>(4));
    EXPECT_FLOAT_EQ(high.camera.resolutionScale, 2.0F);
    EXPECT_EQ(high.camera.upscaling, Camera3D::Upscaling::Sharp);
    EXPECT_FLOAT_EQ(high.camera.sharpness, 0.25F);
    EXPECT_EQ(RenderSettings3D::getQualityCamera(RenderSettings3D::Quality::High).antialiasing, "temporal");
    EXPECT_TRUE(read("{}").camera == Camera3D{});
}

TEST_F(RenderSettings3DTest, RefusesAnUnknownKeyAndAWrongValueWithTheKey) {
    EXPECT_EQ(refusal(R"({"variants": []})"), "The key \"graphics3d\" of \"haylen.json\" has the unknown key \"variants\". It takes \"features\", \"lights\", \"decalTextureSize\", \"quality\", \"antialiasing\", \"samples\", \"toneMapping\", \"resolutionScale\", \"upscaling\" or \"sharpness\".");
    EXPECT_EQ(refusal(R"({"quality": "ultra"})"), "The key \"graphics3d.quality\" of \"haylen.json\" needs \"low\", \"medium\" or \"high\", not \"ultra\".");
    EXPECT_EQ(refusal(R"({"lights": 0})"), "The key \"graphics3d.lights\" of \"haylen.json\" needs a whole number from 1 to 2048, not 0.");
    EXPECT_EQ(refusal(R"({"decalTextureSize": 500})"), "The key \"graphics3d.decalTextureSize\" of \"haylen.json\" needs a power of 2 from 64 to 2048, not 500.");
    EXPECT_EQ(refusal(R"({"samples": 3})"), "The key \"graphics3d.samples\" of \"haylen.json\" needs 1, 2, 4 or 8, not 3.");
    EXPECT_EQ(refusal(R"({"resolutionScale": 8})"), "The key \"graphics3d.resolutionScale\" of \"haylen.json\" needs a number from 0.25 to 4, not 8.");
    EXPECT_EQ(refusal(R"({"antialiasing": ""})"), "The key \"graphics3d.antialiasing\" of \"haylen.json\" needs the name of an antialiasing, such as \"temporal\", \"fxaa\" or \"smaa\", or null for none, not \"\".");
    EXPECT_EQ(refusal(R"({"toneMapping": ""})"), "The key \"graphics3d.toneMapping\" of \"haylen.json\" needs the name of a tone mapping, such as \"agx\", \"aces\", \"reinhard\", \"cineon\", \"neutral\" or \"none\", not \"\".");
    EXPECT_EQ(refusal("[]"), "The key \"graphics3d\" of \"haylen.json\" needs an object, not [].");
}

} // namespace haylen::graphics3d
