#include "haylen/audio/Capture.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "audio/SampleRules.hpp"
#include "haylen/audio/Session.hpp"
#include "haylen/audio/SessionClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"

namespace haylen::audio {

// The capture asks the session to record before the input opens, so a platform takes the microphone in the session that the input records in, and a capture that processes the voice holds the session alone as a call does.
std::shared_ptr<Capture> Capture::open(core::Engine& engine, const Options& options, const core::Lifetime& owner) {
    if (!(options.seconds > 0.0F && options.seconds <= kMaxSeconds)) {
        throw std::invalid_argument("An audio input holds more than 0 and at most 60 seconds of samples between two reads.");
    }

    const InputClient input(engine.findObject(core::Names::intern(InputClient::kName)));
    if (!input.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The app has no audio input. Add a plugin of the microphone, which provides it with its permission.");
    }

    const bool voice = options.processing == Processing::Voice;
    auto capture = std::make_shared<Capture>(Passkey{});
    const SessionClient session(engine.findObject(core::Names::intern(SessionClient::kName)));
    if (session.isPresent()) {
        const Session::Request recording{.category = voice ? Session::Category::SoloAmbient : Session::Category::Ambient, .mixWithOthers = false, .record = true, .voice = voice, .yield = Session::Yield::None};
        capture->lifetimes = engine.getClient<core::LifetimesClient>();
        capture->request = capture->lifetimes.create({});
        static_cast<void>(session.addRequest(recording, capture->request));
    }

    try {
        capture->recording = input.open({.sampleRate = options.sampleRate, .channels = options.channels, .processing = options.processing}, capture->getClient());
    } catch (...) {
        capture->close();
        throw;
    }

    const RecordingClient::Format format = capture->recording.getFormat();
    if (format.sampleRate == 0 || format.channels == 0) {
        capture->close();
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The audio input opened a recording of {} channels at {} Hz, which no stream plays.", format.channels, format.sampleRate));
    }

    const auto frames = static_cast<std::size_t>(std::ceil(static_cast<double>(options.seconds) * static_cast<double>(format.sampleRate)));
    capture->stream = std::make_shared<platform::AudioStream>(format.sampleRate, format.channels, platform::AudioStream::Format::Float32, frames);
    if (owner.hasOwner()) {
        // clang-format off
        capture->ownerEnd = owner.onEnd([weak = std::weak_ptr<Capture>(capture)] {
            if (const std::shared_ptr<Capture> locked = weak.lock()) {
                locked->close();
            }
        });
        // clang-format on
    }

    // An owner that ended while the person answered the prompt of the microphone closed the capture, which never records then.
    if (capture->isOpen()) {
        capture->recording.start();
    }

    return capture;
}

Capture::~Capture() {
    close();
}

std::optional<core::Failure> Capture::getFailure() const {
    if (!recording.isPresent()) {
        return std::nullopt;
    }

    switch (fault.load(std::memory_order_relaxed)) {
    case Fault::Misshapen:
        return core::Failure{.message = "The audio input wrote samples that are no whole frames of 32-bit floats, so the app drops them."};
    case Fault::NotFinite:
        return core::Failure{.message = "The audio input wrote samples that are not finite numbers, so the app drops them."};
    case Fault::None:
        break;
    }

    const RecordingClient::Failure told = recording.getFailure();
    return core::ContractFailure::isGiven(told.code, told.message) ? std::optional(core::ContractFailure::read(told.code, std::string(told.message))) : std::nullopt;
}

void Capture::close() noexcept {
    ownerEnd.disconnect();
    if (recording.isPresent()) {
        recording.stop();
        recording.release();
        recording = {};
    }

    // The request of the session ends with its owner of the kernel, which outlives the engine, so the end reaches a session that ended first as nothing.
    if (request != 0) {
        lifetimes.end(std::exchange(request, 0));
    }
}

// The input writes after its start, which comes after the stream exists, so the thread that records reads the stream without a lock.
std::uint64_t Capture::write(std::span<const std::byte> samples) noexcept {
    const std::size_t frameBytes = sizeof(float) * stream->getChannels();
    const bool aligned = reinterpret_cast<std::uintptr_t>(samples.data()) % alignof(float) == 0;
    if (samples.size() % frameBytes != 0 || !aligned) {
        fault.store(Fault::Misshapen, std::memory_order_relaxed);
        return 0;
    }

    const std::span<const float> floats(reinterpret_cast<const float*>(samples.data()), samples.size() / sizeof(float));
    if (!SampleRules::isFinite(floats)) {
        fault.store(Fault::NotFinite, std::memory_order_relaxed);
        return 0;
    }

    return stream->push(floats);
}

} // namespace haylen::audio
