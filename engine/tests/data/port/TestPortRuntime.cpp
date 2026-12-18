#include "TestPortRuntime.hpp"

#include <memory>

#include "TestPortServices.hpp"
#include "TestPortWindowService.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/port/Player.hpp"

namespace haylen::platform {

int TestPortRuntime::run(int argc, char* argv[]) {
    const auto audio = std::make_shared<TestPortAudioOutput>();
    TestPortRuntime runtime(audio);
    port::Player::installServices(TestPortServices::create(std::filesystem::absolute(argv[0]).parent_path(), audio, std::make_shared<TestPortWindowService>(runtime)));
    if (!port::Player::launchProcess(core::Kernel::Phase::Platform)) {
        return port::Player::getExitStatus();
    }

    port::Player::create(argc, argv);
    const int status = runtime.play();
    port::Player::shutdownProcess();
    return status;
}

void TestPortRuntime::setMaxPixelDensity(float cap) {
    window.setMaxPixelDensity(cap);
    if (gpu::Device* device = port::Player::getGpuDevice()) {
        device->resizeSurface(window.getSurfaceSize());
    }
}

// The app plays one frame at a time until it quits, and an app that never quits fails the run, as one that plays no sound through the output of the port does.
int TestPortRuntime::play() {
    port::Player::initialize();

    int frames = 0;
    while (!closing && frames < kMaxFrames) {
        if (closeRequested) {
            port::Player::findService<EventQueueClient>().handle({.type = EventQueueClient::Type::QuitRequested});
            closing = true;
            break;
        }

        port::Player::frame(kFrameSeconds);
        audio->play();
        ++frames;
    }

    port::Player::cleanup();

    if (!closing) {
        core::Log::error("The app did not quit within {} frames.", kMaxFrames);
        return 1;
    }

    if (audio->getPlayedFrames() == 0) {
        core::Log::error("The app played no sound through the audio output of the test port.");
        return 1;
    }

    core::Log::info("The test port played {} frames of sound through its audio output.", audio->getPlayedFrames());
    return port::Player::getExitStatus();
}

} // namespace haylen::platform

int main(int argc, char* argv[]) {
    return haylen::platform::TestPortRuntime::run(argc, argv);
}
