#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/QualityAdaptation3D.hpp"
#include "haylen/3d/graphics/RenderSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Device.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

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
    EXPECT_EQ(settings.camera.samples, std::nullopt);
    EXPECT_EQ(settings.quality.samples, 1);
    EXPECT_FLOAT_EQ(settings.camera.resolutionScale, 0.75F);
    EXPECT_EQ(settings.camera.post.toneMapping, "aces");
    EXPECT_EQ(settings.lights, RenderSettings3D::kDefaultLights);
    EXPECT_EQ(read(R"({"lights": 64})").lights, 64U);
    EXPECT_EQ(settings.decalTextureSize, RenderSettings3D::kDefaultDecalTextureSize);
    EXPECT_EQ(read(R"({"decalTextureSize": 1024})").decalTextureSize, 1024);

    const RenderSettings3D high = read(R"({"quality": "high", "antialiasing": null, "samples": 4, "resolutionScale": 2, "upscaling": "sharp", "sharpness": 0.25})");
    EXPECT_TRUE(high.camera.antialiasing.empty());
    EXPECT_EQ(high.camera.samples, std::nullopt);
    EXPECT_EQ(high.quality.samples, 4);
    EXPECT_FLOAT_EQ(high.camera.resolutionScale, 2.0F);
    EXPECT_EQ(high.camera.upscaling, Camera3D::Upscaling::Sharp);
    EXPECT_FLOAT_EQ(high.camera.sharpness, 0.25F);
    EXPECT_TRUE(read("{}").camera == Camera3D{});
}

// A mobile GPU starts with a preset below the one of a desktop, by its tier, the keys of the section change its values, and a preset takes their place. A device of the portable tier that is not mobile, such as a page of WebGL2, starts as a desktop does. Every one of them adapts from the start.
TEST_F(RenderSettings3DTest, StartsWithTheQualityThatSuitsTheDevice) {
    struct Case {
        bool mobile = false;
        bool storage = false;
        const char* section = "";
        Quality3D expected{};
    };

    Quality3D sharper = Quality3D::getPreset(Quality3D::Preset::Medium);
    sharper.samples = 4;
    Quality3D whole = Quality3D::getPreset(Quality3D::Preset::Low);
    whole.resolutionScale = 1.0F;
    const std::array cases{
        Case{.mobile = false, .storage = false, .section = "{}", .expected = {}}, Case{.mobile = true, .storage = true, .section = "{}", .expected = Quality3D::getPreset(Quality3D::Preset::Medium)}, Case{.mobile = true, .storage = false, .section = "{}", .expected = whole}, Case{.mobile = true, .storage = true, .section = R"({"samples": 4})", .expected = sharper}, Case{.mobile = true, .storage = true, .section = R"({"quality": "high"})", .expected = Quality3D::getPreset(Quality3D::Preset::High)},
    };
    for (const Case& sample : cases) {
        // clang-format off
        const auto makeDevice = [&sample] {
            gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
            capabilities.mobileGpu = sample.mobile;
            if (!sample.storage) {
                capabilities.maxVertexStorageBuffers = 0;
                capabilities.maxFragmentStorageBuffers = 0;
            }

            return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
        };
        // clang-format on
        test::EngineFixture fixture({{"haylen.json", std::string(R"({"graphics3d": )") + sample.section + "}"}}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        Quality3D expected = sample.expected;
        expected.adaptive = Quality3D::Adaptive{};
        EXPECT_EQ(fixture.engine().getService<Renderer3D>().getQuality(), expected) << sample.section << ' ' << sample.mobile << ' ' << sample.storage;
    }
}

// The pace that the app asks for is no sign of a slow GPU: 30 frames in a second by its own cap, or frames that draw only what changed. The same rare frames without that wish shrink the views, until the whole size comes back because no smaller one brought the null device a better pace. An app that draws no view of 3D keeps the quality however late its frames come.
TEST_F(RenderSettings3DTest, HoldsThePaceOfTheFramesAgainstTheOneThatTheAppAsksFor) {
    struct Case {
        const char* window = "";
        double seconds = 0.0;
        bool draws = true;
        bool shrinks = false;
    };

    for (const Case& sample : {Case{R"({"frameRate": 30})", 1.0 / 30.0, true, false}, Case{R"({"redraw": "onChange"})", 1.0 / 60.0, true, false}, Case{"{}", 1.0 / 30.0, true, true}, Case{"{}", 1.0 / 30.0, false, false}}) {
        test::EngineFixture fixture({{"haylen.json", std::string(R"({"window": )") + sample.window + "}"}});
        ASSERT_TRUE(fixture.readShaders3D());
        Renderer3D& renderer = fixture.engine().getService<Renderer3D>();
        const auto world = std::make_shared<RenderWorld3D>();
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&renderer, &world, &sample](core::Engine&) {
            if (sample.draws) {
                renderer.render(world, Camera3D{});
            }
        }));
        // clang-format on

        bool shrank = false;
        for (int frame = 0; frame < 200; ++frame) {
            fixture.frames(1, sample.seconds);
            const std::optional<QualityAdaptation3D> adaptation = renderer.getQualityAdaptation();
            ASSERT_TRUE(adaptation.has_value());
            shrank = shrank || adaptation->resolutionScale < 1.0F;
        }

        EXPECT_EQ(shrank, sample.shrinks) << sample.window << ' ' << sample.seconds << ' ' << sample.draws;
    }
}

// Nothing measures the GPU of these devices, so the views of a mobile one with a dense screen start small, unless the app names their size, and those of every other device start whole.
TEST_F(RenderSettings3DTest, StartsTheViewsOfAnUnmeasuredMobileDeviceByItsDensity) {
    struct Case {
        bool mobile = false;
        bool measures = false;
        const char* section = "";
        float expected = 1.0F;
    };

    for (const Case& sample : {Case{true, false, "{}", 0.5F}, Case{true, false, R"({"quality": {"shadows": {"distance": 30}}})", 0.5F}, Case{true, false, R"({"quality": "low"})", 1.0F}, Case{true, false, R"({"resolutionScale": 1})", 1.0F}, Case{true, true, "{}", 1.0F}, Case{false, false, "{}", 1.0F}}) {
        // clang-format off
        const auto makeDevice = [&sample] {
            gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
            capabilities.mobileGpu = sample.mobile;
            capabilities.gpuTiming = sample.measures;
            return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
        };
        // clang-format on
        test::EngineFixture fixture({{"haylen.json", std::string(R"({"graphics3d": )") + sample.section + "}"}}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        fixture.device().setPixelDensity(3.0F);
        fixture.frames(2);
        const std::optional<QualityAdaptation3D> adaptation = fixture.engine().getService<Renderer3D>().getQualityAdaptation();
        ASSERT_TRUE(adaptation.has_value());
        EXPECT_FLOAT_EQ(adaptation->resolutionScale, sample.expected) << sample.section << ' ' << sample.mobile << ' ' << sample.measures;
    }
}

// A quality starts from its preset and changes the values that it names, one without a preset starts from what the engine starts with, and the keys of the section for the camera change it last. A light and its shadows keep the values that they name.
TEST_F(RenderSettings3DTest, ReadsAQualityFromItsPresetAndItsValues) {
    const Quality3D quality = read(R"({"antialiasing": "smaa", "quality": {"preset": "low", "shadows": {"distance": 30, "filter": "pcss"}, "lights": 32, "reflectionProbes": {"facesPerFrame": 2}, "lightProbes": {"raysPerFrame": 2048}, "fog": {"slices": 40}, "clouds": {"volumes": true, "resolution": 0.25, "steps": 48}, "levels": {"trianglePixels": 16}, "resolutionScale": 0.5}})").quality;
    EXPECT_EQ(quality.shadows, (Quality3D::Shadows{.mapSize = 512, .cascades = 2, .distance = 30.0F, .filter = lighting3d::Light3D::ShadowFilter::Pcss}));
    EXPECT_EQ(quality.lights, std::optional<std::uint32_t>(32));
    EXPECT_EQ(quality.reflectionProbes.facesPerFrame, 2);
    EXPECT_EQ(quality.lightProbes.raysPerFrame, 2048);
    EXPECT_EQ(quality.fog, (Quality3D::Fog{.resolution = 0.03125F, .slices = 40}));
    EXPECT_EQ(quality.clouds, (Quality3D::Clouds{.volumes = true, .resolution = 0.25F, .steps = 48}));
    EXPECT_EQ(quality.levels, Quality3D::Levels{.trianglePixels = 16.0F});
    EXPECT_EQ(quality.antialiasing, "smaa");
    EXPECT_EQ(quality.samples, 1);
    EXPECT_FLOAT_EQ(quality.resolutionScale, 0.5F);
    EXPECT_EQ(read(R"({"quality": {}})").quality, Quality3D{});
    EXPECT_FALSE(quality.adaptive.has_value());
    EXPECT_EQ(read(R"({"quality": {"adaptive": true}})").quality.adaptive, Quality3D::Adaptive{});
    EXPECT_EQ(read(R"({"quality": {"preset": "low", "adaptive": {"budget": 0.012, "minimumScale": 0.6, "probes": false}}})").quality.adaptive, (Quality3D::Adaptive{.budget = 0.012F, .minimumScale = 0.6F, .probes = false}));

    const Quality3D::Shadows resolved = quality.shadows.resolve({.shadowMapSize = 2048, .shadowDistance = 80.0F, .shadowFilter = lighting3d::Light3D::ShadowFilter::Pcf});
    EXPECT_EQ(resolved, (Quality3D::Shadows{.mapSize = 2048, .cascades = 2, .distance = 80.0F, .filter = lighting3d::Light3D::ShadowFilter::Pcf}));
}

TEST_F(RenderSettings3DTest, RefusesAnUnknownKeyAndAWrongValueWithTheKey) {
    EXPECT_EQ(refusal(R"({"variants": []})"), "The key \"graphics3d\" of \"haylen.json\" has the unknown key \"variants\".");
    EXPECT_EQ(refusal(R"({"quality": "ultra"})"), "The key \"graphics3d.quality\" of \"haylen.json\" needs \"low\", \"medium\" or \"high\", not \"ultra\".");
    EXPECT_EQ(refusal(R"({"quality": {"shadows": {"mapSize": 1000}}})"), "The key \"graphics3d.quality.shadows.mapSize\" of \"haylen.json\" needs a power of 2 from 256 to 2048, not 1000.");
    EXPECT_EQ(refusal(R"({"quality": {"shadows": {"cascades": 5}}})"), "The key \"graphics3d.quality.shadows.cascades\" of \"haylen.json\" needs a whole number from 1 to 4, not 5.");
    EXPECT_EQ(refusal(R"({"lights": 64, "quality": {"lights": 65}})"), "The key \"graphics3d.quality.lights\" of \"haylen.json\" needs a whole number from 1 to 64, the lights that \"graphics3d.lights\" of \"haylen.json\" makes room for, not 65.");
    EXPECT_EQ(refusal(R"({"quality": {"adaptive": {"budget": 0}}})"), "The key \"graphics3d.quality.adaptive.budget\" of \"haylen.json\" needs a number of seconds above 0, such as 0.014, not 0.");
    EXPECT_NE(refusal(R"({"quality": {"adaptive": {"minimumScale": 0.1}}})").find("graphics3d.quality.adaptive.minimumScale"), std::string::npos);
    EXPECT_NE(refusal(R"({"features": ["shadows"], "quality": {"shadows": {"filter": "vsm"}}})").find("Add \"softShadows\" to \"graphics3d.features\""), std::string::npos);
    EXPECT_EQ(refusal(R"({"lights": 0})"), "The key \"graphics3d.lights\" of \"haylen.json\" needs a whole number from 1 to 2048, not 0.");
    EXPECT_EQ(refusal(R"({"decalTextureSize": 500})"), "The key \"graphics3d.decalTextureSize\" of \"haylen.json\" needs a power of 2 from 64 to 2048, not 500.");
    EXPECT_EQ(refusal(R"({"samples": 3})"), "The key \"graphics3d.samples\" of \"haylen.json\" needs 1, 2, 4 or 8, not 3.");
    EXPECT_EQ(refusal(R"({"resolutionScale": 8})"), "The key \"graphics3d.resolutionScale\" of \"haylen.json\" needs a number from 0.25 to 4, not 8.");
    EXPECT_EQ(refusal(R"({"antialiasing": ""})"), "The key \"graphics3d.antialiasing\" of \"haylen.json\" needs the name of an antialiasing, such as \"temporal\", \"fxaa\" or \"smaa\", or null for none, not \"\".");
    EXPECT_EQ(refusal(R"({"toneMapping": ""})"), "The key \"graphics3d.toneMapping\" of \"haylen.json\" needs the name of a tone mapping, such as \"agx\", \"aces\", \"reinhard\", \"cineon\", \"neutral\" or \"none\", not \"\".");
    EXPECT_EQ(refusal("[]"), "The key \"graphics3d\" of \"haylen.json\" needs an object, not [].");
}

} // namespace haylen::graphics3d
