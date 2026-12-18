#include "TestPortRuntime.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "TestPortServices.hpp"
#include "TestPortWindowService.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/port/Process.hpp"

namespace haylen::platform {

// The test port reaches the point of its platform at once, so the launch phases up to the platform one run together.
int TestPortRuntime::run(int argc, char* argv[]) {
    const auto audio = std::make_shared<TestPortAudioOutput>();
    TestPortRuntime runtime(audio);
    port::Process::start(TestPortServices::create(std::filesystem::absolute(argv[0]).parent_path(), audio, std::make_shared<TestPortWindowService>(runtime)));
    const core::EmbeddingClient embedding = port::Process::findService<core::EmbeddingClient>();
    if (!embedding.launch(core::EmbeddingClient::Phase::Platform)) {
        return embedding.getExitStatus();
    }

    std::vector<HaylenString> arguments;
    for (char* argument : std::span(argv, static_cast<std::size_t>(argc))) {
        arguments.push_back(core::ContractValues::toC(std::string_view(argument)));
    }

    // A port plays sound only through the audio output it provides, and the debugger may halt its frames.
    embedding.create({.arguments = arguments, .canHaltFrames = true});
    const int status = runtime.play(embedding);
    embedding.shutdown();
    return status;
}

// The app plays one frame at a time until it quits, and an app that never quits fails the run, as one that plays no sound through the output of the port does.
int TestPortRuntime::play(const core::EmbeddingClient& embedding) {
    embedding.start();

    int frames = 0;
    while (!closing && frames < kMaxFrames) {
        if (closeRequested) {
            port::Process::findService<EventQueueClient>().handle({.type = EventQueueClient::Type::QuitRequested});
            closing = true;
            break;
        }

        embedding.frame(kFrameSeconds);
        audio->play();
        ++frames;
    }

    embedding.destroy();

    if (!closing) {
        core::Log::error("The app did not quit within {} frames.", kMaxFrames);
        return 1;
    }

    if (audio->getPlayedFrames() == 0) {
        core::Log::error("The app played no sound through the audio output of the test port.");
        return 1;
    }

    core::Log::info("The test port played {} frames of sound through its audio output.", audio->getPlayedFrames());
    return embedding.getExitStatus();
}

} // namespace haylen::platform

int main(int argc, char* argv[]) {
    return haylen::platform::TestPortRuntime::run(argc, argv);
}
