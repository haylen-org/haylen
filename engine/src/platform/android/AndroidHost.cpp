#include "platform/android/AndroidHost.hpp"

#include "haylen/core/Engine.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/Player.hpp"
#include "platform/android/AndroidActivity.hpp"
#include "platform/android/AndroidRuntime.hpp"
#include "platform/android/AndroidTextInput.hpp"
#include "platform/android/JavaBridge.hpp"

namespace haylen::platform {

// The devices of Vulkan and OpenGL ES start during the call that creates them.
bool AndroidHost::prepareGpuDevice() {
    return true;
}

std::unique_ptr<gpu::Device> AndroidHost::createGpuDevice() {
    return Player::openGpuDevice(runtime.getGraphics());
}

// Native events wait in Java while no app runs, so the ones that come while an app stops reach the next app instead of none. The scenes that the app pushed as it started enter only in its first frame, which decides whether the app takes back, so back stays with the app until that frame played.
void AndroidHost::appStarted(core::Engine&, bool) {
    JavaBridge::setAppRunning(true);
    reportBack(true);
}

void AndroidHost::appStopping() {
    JavaBridge::setAppRunning(false);
}

void AndroidHost::framePlayed(core::Engine& engine) {
    reportBack(engine.isBackCaptured() || AndroidTextInput::isEditing() || isLaunched());
}

// Back reaches the app only through the back callback of the activity, which is enabled only while the app takes back, plays as a launched app or edits a text field, so the predictive back animation of the system plays only when back leaves the app. The callback of a new activity holds back until the first report.
void AndroidHost::reportBack(bool captured) {
    if (captured == backReported) {
        return;
    }

    backReported = captured;
    JavaBridge::captureBack(captured);
}

// The on-screen keyboard and the swipes of touchpads arrive from the UI thread in window pixels.
void AndroidHost::preparePostedEvent(Event& event) const {
    if (event.type == Event::Type::KeyboardChanged) {
        event.keyboardFrame = AndroidActivity::toFramebuffer(event.keyboardFrame);
    }

    if (event.type == Event::Type::MouseMove || event.type == Event::Type::MouseScroll) {
        event.position = event.position * NativeWindow::getScale();
    }
}

audio::Mixer::Setup AndroidHost::getAudioSetup() const {
    return {.device = true};
}

// The views of Android plugins reserve edges in window pixels.
math::Insets AndroidHost::getReservedInsets() const {
    return AndroidActivity::toFramebuffer(getNativeViews().getReservedInsets());
}

} // namespace haylen::platform
