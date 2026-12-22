#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/audio/Decoder.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::io {
class PackageReader;
}

namespace haylen::audio {

// The decoders of sound files, which the audio plugin provides as the source-only service `haylen.audio.SoundDecoders`, and to plugins of any language as the registry `haylen.audio.Decoders` of the contract, and which the `sound` asset type and `Sound` read every file through. The built-in plugins `haylen.audio.vorbis` and `haylen.audio.miniaudio` add the decoders of the engine, of Ogg Vorbis and of WAV, FLAC and MP3, as they start, and `add` adds the decoder of a plugin, which a file whose first bytes it recognizes opens through before the decoders added earlier, the decoder added last first. A plugin whose files load as `sound` by their extension also adds that extension with `assets::Manager::addExtensions`. Any thread may find a decoder while the frame thread adds one.
class Decoders final {
  public:
    static constexpr std::string_view kService = "haylen.audio.SoundDecoders";

    Decoders() = default;

    Decoders(const Decoders&) = delete;
    Decoders& operator=(const Decoders&) = delete;

    // Adds a decoder until its owner ends or the connection is disconnected. Throws `std::invalid_argument` for a decoder without extensions or with an extension that does not start with a dot.
    core::Connection add(std::shared_ptr<const Decoder> decoder, core::Lifetime owner);

    // Returns the decoder that recognizes the file. Throws `std::runtime_error` with the extensions of the formats that the decoders read when none recognizes it.
    [[nodiscard]] std::shared_ptr<const Decoder> find(io::PackageReader& reader) const;

    // Opens the file through the decoder that recognizes it.
    [[nodiscard]] std::unique_ptr<Decoder::Stream> open(std::shared_ptr<io::PackageReader> reader) const;

    // The extensions of the formats that the decoders read, each once, those of the decoders added last first.
    [[nodiscard]] std::vector<std::string> getExtensions() const;

  private:
    // A decoder with the link of its connection, whose state the frame thread changes while other threads find decoders.
    struct Entry final : core::Connection::Link {
        std::shared_ptr<const Decoder> decoder;
        core::Lifetime owner;
        std::atomic<bool> connected = true;
        std::atomic<bool> blocked = false;

        void disconnect() override {
            connected.store(false, std::memory_order_release);
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected.load(std::memory_order_acquire) && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked.store(value, std::memory_order_release);
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked.load(std::memory_order_acquire);
        }
    };

    // The decoders that answer now, the decoder added last first.
    [[nodiscard]] std::vector<std::shared_ptr<const Decoder>> getAnswering() const;

    mutable std::mutex mutex;
    std::vector<std::shared_ptr<Entry>> entries;
};

} // namespace haylen::audio
