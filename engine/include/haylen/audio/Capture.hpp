#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "haylen/audio/InputClient.hpp"
#include "haylen/audio/RecordingClient.hpp"
#include "haylen/audio/SinkProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/platform/AudioStream.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::audio {

// An open recording of the audio input that a plugin provides as `haylen.audio.Input`, such as the microphone of the device, whose samples arrive in an audio stream that the app reads, measures or plays as a voice. The audio session records while it is open, as a call when it processes the voice, and it closes when the app closes it or its owner ends. Every call runs on the frame thread besides `write`, which the thread that records calls.
class Capture final : public SinkProvider {
    struct Passkey {
        explicit Passkey() = default;
    };

  public:
    using Processing = InputClient::Processing;

    // The seconds of samples that the stream holds between two reads of the app.
    static constexpr float kDefaultSeconds = 1.0F;
    static constexpr float kMaxSeconds = 60.0F;

    // A rate or channels of 0 take those of the input.
    struct Options {
        std::uint32_t sampleRate = 0;
        std::uint32_t channels = 0;
        Processing processing = Processing::None;
        float seconds = kDefaultSeconds;
    };

    // Opens a recording of the input of the engine that closes when the owner ends, and returns a closed one for an owner that ended already. Throws `core::ContractError` with `unsupported` where no plugin provides the input and with the error of the input where it refuses, such as `denied` while the person has not granted the microphone, and `std::invalid_argument` for seconds outside the bounds.
    [[nodiscard]] static std::shared_ptr<Capture> open(core::Engine& engine, const Options& options, const core::Lifetime& owner);

    explicit Capture(Passkey) noexcept {}
    ~Capture() override;

    Capture(const Capture&) = delete;
    Capture& operator=(const Capture&) = delete;

    // The stream that the samples arrive in, which outlives the capture, so a voice that plays it goes silent once the capture closes.
    [[nodiscard]] const std::shared_ptr<platform::AudioStream>& getStream() const noexcept {
        return stream;
    }

    [[nodiscard]] bool isOpen() const noexcept {
        return recording.isPresent();
    }

    // Why the recording stopped working, or none while it works or after it closed.
    [[nodiscard]] std::optional<core::Failure> getFailure() const;

    // Stops and releases the recording and ends its request of the audio session. Closing a closed capture does nothing.
    void close() noexcept;

    [[nodiscard]] std::uint64_t write(std::span<const std::byte> samples) noexcept override;

  private:
    // A block that is no whole frames at an address that floats align to, and one that holds a sample that is not a finite number.
    enum class Fault : std::uint8_t {
        None,
        Misshapen,
        NotFinite,
    };

    RecordingClient recording;
    core::LifetimesClient lifetimes;
    HaylenOwner request = 0;
    std::shared_ptr<platform::AudioStream> stream;
    core::Connection ownerEnd;

    // What was wrong with the last block that the thread that records refused, which the frame thread reports as the failure of the recording.
    std::atomic<Fault> fault{Fault::None};
};

} // namespace haylen::audio
