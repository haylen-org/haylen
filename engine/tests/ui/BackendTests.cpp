#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PressSeries.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::ui {

class BackendTest : public ::testing::Test {
  protected:
    BackendTest() {
        backend.emplace(panes, getEngine().getWindow(), getEngine().getSystem());
    }

    core::Engine& getEngine() {
        return fixture.engine();
    }

    // Starts the engine again on a device of another system, with a backend that follows it.
    void restartOn(platform::SystemInfo::Os os) {
        backend.reset();
        platform::SystemInfo info = getEngine().getSystem().getInfo();
        info.os = os;
        fixture.device().setSystemInfo(info);
        fixture.restart();
        backend.emplace(panes, getEngine().getWindow(), getEngine().getSystem());
    }

    void frame() {
        const graphics::Viewport& viewport = getEngine().getService<graphics::Viewport>();
        getEngine().getFrameComposer().beginFrame(viewport, math::Color::black());
        backend->beginFrame(1.0F / 60.0F, viewport, getEngine().getService<input::Input>(), navigation);
        backend->render(getEngine().getService<graphics2d::Renderer2D>());
        getEngine().getFrameComposer().endFrame(fixture.device().isTransparent());
    }

    // The viewport of the fixture maps framebuffer pixels onto design units one to one at the scale of 1, so a point is in the units of the UI and of the framebuffer alike.
    void send(PointerEvent::Kind kind, math::Vec2 position = {}) {
        backend->handlePointer({.kind = kind, .position = position, .framebufferPosition = position});
    }

    [[nodiscard]] const PointerFrame& getPointer() const {
        return backend->getPointer();
    }

    test::EngineFixture fixture;
    Panes panes;
    std::optional<Backend> backend;
    NavigationInput navigation;
};

// A press where the pointer only arrives, as the click of a pen or a remote desktop that moves and presses at once, lands in the frame after the pointer arrived, so the item under the pointer hovers first and takes the press.
TEST_F(BackendTest, HoversWhereAPressArrivesBeforeThePressLands) {
    send(PointerEvent::Kind::Down, {150.0F, 130.0F});
    frame();
    EXPECT_EQ(getPointer().getPosition(), (math::Vec2{150.0F, 130.0F}));
    EXPECT_FALSE(getPointer().isDown());
    frame();
    EXPECT_TRUE(getPointer().hasBegun());
}

// A left press with the Control key of a Mac reads as a right press and lets go as a right press without the key, while the same press elsewhere stays a left press.
TEST_F(BackendTest, ReadsALeftPressWithControlOfAMacAsARightPress) {
    // clang-format off
    const auto pressWithControl = [this] {
        send(PointerEvent::Kind::Move, {150.0F, 130.0F});
        frame();
        backend->handlePointer({.kind = PointerEvent::Kind::Down, .position = {150.0F, 130.0F}, .framebufferPosition = {150.0F, 130.0F}, .modifiers = {.control = true}});
        frame();
    };
    // clang-format on

    restartOn(platform::SystemInfo::Os::Windows);
    pressWithControl();
    EXPECT_TRUE(getPointer().hasBegun(input::MouseButton::Left));

    restartOn(platform::SystemInfo::Os::MacOs);
    pressWithControl();
    EXPECT_TRUE(getPointer().hasBegun(input::MouseButton::Right));
    EXPECT_FALSE(getPointer().isDown(input::MouseButton::Left));
    send(PointerEvent::Kind::Up, {150.0F, 130.0F});
    frame();
    EXPECT_TRUE(getPointer().hasLifted(input::MouseButton::Right));
    send(PointerEvent::Kind::Down, {150.0F, 130.0F});
    frame();
    EXPECT_TRUE(getPointer().hasBegun(input::MouseButton::Left));
}

// The window shows the cursor that a control under the pointer asks for in a frame, and the arrow again once no control asks.
TEST_F(BackendTest, ShowsTheCursorThatAControlAsksForInAFrame) {
    frame();
    EXPECT_EQ(fixture.device().getCursor(), platform::Window::Cursor::Default);

    const graphics::Viewport& viewport = getEngine().getService<graphics::Viewport>();
    getEngine().getFrameComposer().beginFrame(viewport, math::Color::black());
    backend->beginFrame(1.0F / 60.0F, viewport, getEngine().getService<input::Input>(), navigation);
    backend->setCursor(platform::Window::Cursor::IBeam);
    backend->render(getEngine().getService<graphics2d::Renderer2D>());
    getEngine().getFrameComposer().endFrame(fixture.device().isTransparent());
    EXPECT_EQ(fixture.device().getCursor(), platform::Window::Cursor::IBeam);

    frame();
    EXPECT_EQ(fixture.device().getCursor(), platform::Window::Cursor::Default);
}

// A finger comes back faster and lands farther away than a mouse, whose clicks count together within the time that the person set in the system, and a flick is no part of a series.
TEST_F(BackendTest, CountsQuickPressesByTheDevice) {
    using Device = PointerEvent::Device;
    struct Case {
        Device device = Device::Mouse;
        float mouseInterval = 0.0F;
        float pause = 0.0F;
        float way = 0.0F;
        float drag = 0.0F;
        int clicks = 0;
    };

    const std::vector<Case> cases = {
        {Device::Mouse, 0.5F, 0.4F, 3.0F, 0.0F, 2}, {Device::Mouse, 0.5F, 0.4F, 20.0F, 0.0F, 1}, {Device::Mouse, 0.5F, 0.6F, 0.0F, 0.0F, 1}, {Device::Mouse, 0.9F, 0.6F, 0.0F, 0.0F, 2}, {Device::Touch, 0.9F, 0.3F, 40.0F, 0.0F, 2}, {Device::Touch, 0.9F, 0.4F, 0.0F, 0.0F, 1}, {Device::Touch, 0.9F, 0.2F, 0.0F, 100.0F, 1},
    };

    for (const Case& entry : cases) {
        SCOPED_TRACE(::testing::Message() << "interval " << entry.mouseInterval << ", pause " << entry.pause << ", way " << entry.way << ", drag " << entry.drag);
        PointerFrame pointer;
        pointer.setPressSeries({.mouse = {.interval = entry.mouseInterval, .distance = input::PressSeries::kMouse.distance}});
        // clang-format off
        const auto step = [&pointer, &entry](float x, bool down, float seconds) {
            pointer.apply({.device = entry.device, .position = math::Vec2{x, 50.0F}});
            pointer.apply({.kind = PointerFrame::Input::Kind::Button, .device = entry.device, .down = down});
            pointer.advance(seconds);
        };
        // clang-format on
        step(100.0F, true, 0.01F);
        ASSERT_EQ(pointer.getButton().clicks, 1);
        step(100.0F + entry.drag, true, 0.01F);
        step(100.0F, false, 0.01F);
        step(100.0F + entry.way, true, entry.pause);
        EXPECT_EQ(pointer.getButton().clicks, entry.clicks);
    }
}

// Frames that move, press and release the pointer as other frames did allocate nothing for its inputs.
TEST_F(BackendTest, AllocatesNothingForThePointerOnceWarm) {
    // Each frame moves the pointer, presses, moves it while pressed or lets go, as a person can.
    // clang-format off
    const auto frames = [this](int count) {
        constexpr std::array kKinds{PointerEvent::Kind::Move, PointerEvent::Kind::Down, PointerEvent::Kind::Move, PointerEvent::Kind::Up};
        for (int index = 0; index < count; ++index) {
            const math::Vec2 place{150.0F + static_cast<float>((index / 2) % 3), 130.0F};
            send(kKinds[static_cast<std::size_t>(index % 4)], place);
            frame();
        }
    };
    // clang-format on

    frames(20);
    const test::AllocationTracker tracker;
    frames(40);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::ui
