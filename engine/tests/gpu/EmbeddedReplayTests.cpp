#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/EmbeddedRecording.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"
#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::platform {

// Records the input of an embedded app on the device of each graphics API, plays the bytes of the recording on the app that started again and compares what it drew with the reference `embedded-replay.png`, whose flat squares hold whole pixels, so every API draws the same bytes.
class EmbeddedReplayTest : public ::testing::TestWithParam<gpu::Api> {
  protected:
    static constexpr int kWidth = 96;
    static constexpr int kHeight = 64;
    static constexpr float kSide = 16.0F;

    // Leaves a square around every press of the mouse, in the next color of its own, and paints the squares in white while the key A is down.
    class Stamps final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.stamps");
            definition.setName("Stamps");
            definition.hook<&Stamps::update>(core::Stages::kUpdate);
            definition.hook<&Stamps::render>(core::Stages::kRender);
        }
        void update(core::Engine& engine, const StageContext&) {
            const input::Input& input = engine.getService<input::Input>();
            if (input.isMousePressed(input::MouseButton::Left)) {
                squares.push_back(input.getMouseFramebufferPosition());
            }

            bright = input.isKeyDown(input::Key::A);
        }
        void render(core::Engine& engine, const StageContext&) {
            graphics2d::Renderer2D& renderer = engine.getService<graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.drawRect({0.0F, 0.0F, static_cast<float>(kWidth), static_cast<float>(kHeight)}, math::Color::fromHex(0x204060FFU));
            for (std::size_t index = 0; index < squares.size(); ++index) {
                const math::Color color = index % 2 == 0 ? math::Color::fromHex(0xE0A040FFU) : math::Color::fromHex(0x60C080FFU);
                renderer.drawRect({squares[index].x - kSide / 2.0F, squares[index].y - kSide / 2.0F, kSide, kSide}, bright ? math::Color::white() : color);
            }
        }

      private:
        std::vector<math::Vec2> squares;
        bool bright = false;
    };

    void SetUp() override {
        if (GetParam() == gpu::Api::None) {
            FAIL() << "The variable \"HAYLEN_TEST_GRAPHICS_API\" names no graphics API.";
        }

        errors = std::make_unique<test::LoggedErrors>();
        // clang-format off
        const auto makeDevice = [this]() -> std::unique_ptr<gpu::Device> {
            return test::GpuFixture::makeDevice(GetParam(), surface);
        };
        // clang-format on
        try {
            fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        } catch (const std::runtime_error& error) {
            if (test::GpuFixture::isApiRequired()) {
                FAIL() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << error.what();
            }

            GTEST_SKIP() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\" cannot start on this machine: " << error.what();
        }

        const std::string manifest = R"({"name": "Stamps", "identifier": "com.haylen.app.stamps", "design": {"width": 96, "height": 64}})";
        EmbeddedRuntime::Options options;
        options.package = std::make_shared<io::MemoryPackage>("stamps", std::map<std::string, std::vector<std::uint8_t>>{{"haylen.json", std::vector<std::uint8_t>(manifest.begin(), manifest.end())}});
        options.size = {static_cast<float>(kWidth), static_cast<float>(kHeight)};
        // clang-format off
        options.createApplication = [] {
            return std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) { set.add(std::make_unique<Stamps>()); });
        };
        // clang-format on
        runtime = fixture->engine().getService<EmbeddedRuntimesPlugin>().create(std::move(options));
    }

    // The app and its texture go before the device that drew them.
    void TearDown() override {
        runtime.reset();
        fixture.reset();
        surface.reset();
        if (errors && !IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    void press(math::Vec2 position) {
        runtime->handleEvent({.type = Event::Type::MouseMove, .position = position});
        runtime->handleEvent({.type = Event::Type::MouseDown, .mouseButton = input::MouseButton::Left, .position = position});
        fixture->frames(2);
        runtime->handleEvent({.type = Event::Type::MouseUp, .mouseButton = input::MouseButton::Left, .position = position});
        fixture->frames(1);
    }

    void capture(std::optional<graphics::Image>& image) {
        std::string failure;
        bool done = false;
        const core::LifetimeSource reading;
        // clang-format off
        runtime->capture([&](core::Result<graphics::Image> read) {
            if (read.isOk()) {
                image = std::move(read).getValue();
            } else {
                failure = read.getFailure().message;
            }

            done = true;
        }, reading.getLifetime());
        // clang-format on
        ASSERT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the embedded app never finished.";
        ASSERT_TRUE(image.has_value()) << failure;
    }

    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<test::OffscreenSurface> surface;
    std::unique_ptr<test::EngineFixture> fixture;
    std::shared_ptr<EmbeddedRuntime> runtime;
};

TEST_P(EmbeddedReplayTest, DrawsTheReferenceAgainFromARecording) {
    runtime->start();
    runtime->setFocused(true);
    runtime->startRecording();
    press({16.0F, 16.0F});
    press({48.0F, 32.0F});
    runtime->handleEvent({.type = Event::Type::KeyDown, .key = input::Key::A});
    fixture->frames(2);
    runtime->handleEvent({.type = Event::Type::KeyUp, .key = input::Key::A});
    press({80.0F, 48.0F});
    const std::string bytes = runtime->stopRecording()->toBytes();

    runtime->setFocused(false);
    runtime->restart();
    std::optional<bool> completed;
    runtime->play(std::make_shared<EmbeddedRecording>(EmbeddedRecording::fromBytes(bytes)), [&completed](bool value) { completed = value; });
    ASSERT_TRUE(fixture->frameUntil([&completed] { return completed.has_value(); }));
    EXPECT_TRUE(*completed);

    std::optional<graphics::Image> image;
    ASSERT_NO_FATAL_FAILURE(capture(image));
    test::ImageComparison::expectReference(*image, "embedded-replay", {.channel = 2, .allowedPixels = 0});

    // Every run lets go of what it made on the device.
    runtime->stop();
    EXPECT_TRUE(runtime->getLeaks().empty()) << runtime->getLeaks().front().name;
}

INSTANTIATE_TEST_SUITE_P(Devices, EmbeddedReplayTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(EmbeddedReplayTest);

} // namespace haylen::platform
