#include "runtime/android/EglContext.hpp"

#include <gtest/gtest.h>

#include <array>
#include <memory>
#include <optional>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/android/ImageWindow.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::platform::android {

// Draws through the context of the apps into the window of an image reader, which comes and goes as the window of an activity does.
class EglContextTest : public test::GpuFixture {
  public:
    [[nodiscard]] static std::vector<gpu::Api> getContextApis() {
        std::vector<gpu::Api> apis = getTestedApis();
        std::erase_if(apis, [](gpu::Api api) { return api != gpu::Api::OpenGlEs; });
        return apis;
    }

  protected:
    static constexpr int kWidth = 32;
    static constexpr int kHeight = 24;

    [[nodiscard]] std::unique_ptr<gpu::Device> startDevice(std::unique_ptr<test::OffscreenSurface>&) override {
        context = std::make_unique<EglContext>(1, true);
        openWindow();
        return gpu::Devices::create(gpu::Api::OpenGlEs, describeSurface(), getDeviceOptions());
    }

    void SetUp() override {
        GpuFixture::SetUp();

        if (IsSkipped() || HasFatalFailure()) {
            return;
        }

        const std::array<gpu::Device::ColorTarget, 1> formats{};
        plane = device().makePipeline({.program = program("plane"), .colors = formats, .swapchain = true, .label = "haylen-test-window-plane"});
    }

    // The device goes before the context, and the context lets go of the window before the reader that owns it.
    void TearDown() override {
        if (plane.isValid()) {
            device().destroy(plane);
        }

        GpuFixture::TearDown();
        context.reset();
        window.reset();
    }

    void openWindow() {
        window = std::make_unique<test::ImageWindow>(kWidth, kHeight, test::ImageWindow::Alpha::Opaque);
        context->attachWindow(*window->getNative());
    }

    void closeWindow() {
        device().detachSurface();
        context->releaseWindow();
        window.reset();
    }

    [[nodiscard]] gpu::Surface describeSurface() const {
        return {.kind = gpu::SurfaceKind::Gl, .gl = context.get(), .size = {.width = kWidth, .height = kHeight, .windowWidth = kWidth, .windowHeight = kHeight}};
    }

    // Plays one frame whose only pass draws the color over a black clear, and expects the window to show it.
    void expectFrame(math::Color color) {
        device().beginPass({.clear = math::Color::black(), .label = "haylen-test-window"});
        device().applyPipeline(plane);
        drawPlane(color);
        device().endPass();
        device().commit();

        const std::optional<math::Color> middle = window->readMiddle();
        ASSERT_TRUE(middle.has_value()) << "The window received no image of the device.";
        EXPECT_TRUE(isNear(*middle, color));
    }

    std::unique_ptr<EglContext> context;
    std::unique_ptr<test::ImageWindow> window;
    gpu::Device::Pipeline plane;
};

// The first frame of an app has one pass, which nothing offscreen comes before, so the window is the first framebuffer that the context draws into.
TEST_P(EglContextTest, ShowsTheDrawsOfAFrameOfOnePassFromTheFirstFrameOn) {
    for (const math::Color color : {math::Color{0.0F, 1.0F, 0.0F, 1.0F}, math::Color{1.0F, 0.0F, 1.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}}) {
        expectFrame(color);
    }
}

// An app that comes back from the home screen draws into another window with the objects it had, among them those that it made while it had no window.
TEST_P(EglContextTest, ShowsTheDrawsOfAFrameOfOnePassInEveryWindowThatComesBack) {
    expectFrame({0.0F, 1.0F, 0.0F, 1.0F});

    for (const math::Color color : {math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}, math::Color{1.0F, 1.0F, 0.0F, 1.0F}}) {
        closeWindow();
        static_cast<void>(makeTarget(4, 4));
        openWindow();
        device().attachSurface(describeSurface());
        expectFrame(color);
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, EglContextTest, ::testing::ValuesIn(EglContextTest::getContextApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(EglContextTest);

} // namespace haylen::platform::android
