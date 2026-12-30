#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/EngineFixture.hpp"
#include "support/UiFixture.hpp"

namespace haylen::test {

// Shows GUIs in the light theme through the device of each graphics API and reads the pixels of the screen.
class GpuUiTest : public ::testing::TestWithParam<gpu::Api> {
  protected:
    // The GUIs of an engine that draws with the device of the test.
    class App final : public UiFixture {
      public:
        explicit App(std::unique_ptr<EngineFixture> engineFixture) : UiFixture(std::move(engineFixture)) {}
    };

    void SetUp() override {
        if (GetParam() == gpu::Api::None) {
            FAIL() << "The variable \"HAYLEN_TEST_GRAPHICS_API\" names no graphics API.";
        }

        errors = std::make_unique<LoggedErrors>();

        // clang-format off
        const auto makeDevice = [this]() -> std::unique_ptr<gpu::Device> {
            return GpuFixture::makeDevice(GetParam(), surface);
        };
        // clang-format on
        try {
            app = std::make_unique<App>(std::make_unique<EngineFixture>(std::map<std::string, std::string>{}, nullptr, EngineFixture::Options{.gpuDevice = makeDevice}));
        } catch (const std::runtime_error& error) {
            const std::string_view api = core::EnumNames<gpu::Api>::name(GetParam());
            if (GpuFixture::isApiRequired()) {
                FAIL() << "The device of \"" << api << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << error.what();
            }

            GTEST_SKIP() << "The device of \"" << api << "\" cannot start on this machine: " << error.what();
        }

        app->getUi().setTheme("light");
    }

    // The engine and its device go before the surface they draw into.
    void TearDown() override {
        app.reset();
        surface.reset();
        if (errors && !IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    void readScreen(std::optional<graphics::Image>& image) {
        bool done = false;
        const core::LifetimeSource reading;
        // clang-format off
        app->getEngine().captureScreen([&](core::Result<graphics::Image> read) {
            if (read.isOk()) {
                image = std::move(read).getValue();
            }

            done = true;
        }, reading.getLifetime());
        // clang-format on
        ASSERT_TRUE(app->getFixture().frameUntil([&done] { return done; })) << "The screen never arrived.";
        ASSERT_TRUE(image.has_value());
    }

    // How much darker than the white page the screen is at a point of the UI, in 255ths.
    [[nodiscard]] float getShade(const graphics::Image& image, math::Vec2 point) {
        const float scale = static_cast<float>(image.getWidth()) / app->getUi().getBackend().getDisplayRect().width;
        const int x = std::clamp(static_cast<int>(std::floor(point.x * scale)), 0, image.getWidth() - 1);
        const int y = std::clamp(static_cast<int>(std::floor(point.y * scale)), 0, image.getHeight() - 1);
        return (1.0F - image.getPixel(x, y).g) * 255.0F;
    }

    std::unique_ptr<LoggedErrors> errors;
    std::unique_ptr<OffscreenSurface> surface;
    std::unique_ptr<App> app;
};

} // namespace haylen::test
