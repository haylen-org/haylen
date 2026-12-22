#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoder.hpp"

namespace haylen::graphics {

// The decoders of image files, which the graphics plugin provides as the source-only service `haylen.graphics.ImageFormats`, and to plugins of any language as the registry `haylen.graphics.ImageDecoders` of the contract, and which every image that the engine reads goes through: the `texture`, `image` and `colorLut` asset types, the images of Tiled maps, of particles and of glTF files and `graphics.decodeImage`. It holds from the start the decoders of the engine, of PNG, JPEG, WebP, TGA, BMP and GIF files and of Radiance `.hdr` files, and `add` adds the decoder of a plugin, which a file whose first bytes it recognizes decodes through before the decoders added earlier, the decoder added last first. Every decode reads the size that the header of the file declares and refuses a side longer than the largest side of the caller before a pixel is decoded. A plugin whose files load as `texture` by their extension also adds that extension with `assets::Manager::addExtensions`. Any thread may decode while the frame thread adds a decoder.
class ImageDecoders final {
  public:
    static constexpr std::string_view kService = "haylen.graphics.ImageFormats";

    ImageDecoders();

    ImageDecoders(const ImageDecoders&) = delete;
    ImageDecoders& operator=(const ImageDecoders&) = delete;

    // Adds a decoder until its owner ends or the connection is disconnected. Throws `std::invalid_argument` for a decoder without extensions or with an extension that does not start with a dot.
    core::Connection add(std::shared_ptr<const ImageDecoder> decoder, core::Lifetime owner);

    // Returns the decoder that recognizes the file. Throws `std::runtime_error` that names the format of a file that Haylen knows and reads in another way, or the extensions of the formats that the decoders read.
    [[nodiscard]] std::shared_ptr<const ImageDecoder> find(std::span<const std::uint8_t> encoded, std::string_view file = {}) const;

    // Reads the size that the header of a file declares through the decoder that recognizes it. Throws `std::runtime_error` with the extensions of the formats that the decoders read when none recognizes the file, and as the decoder throws.
    [[nodiscard]] ImageDecoder::Size measure(std::span<const std::uint8_t> encoded, std::string_view file = {}) const;

    // Decodes a file into RGBA8 pixels. Throws `std::runtime_error` as `decodePixels` does and for an image of high dynamic range, whose light only a texture keeps.
    [[nodiscard]] Image decode(std::span<const std::uint8_t> encoded, int maxSide = Image::kMaxSide, std::string_view file = {}) const;

    // Decodes a file into the pixels of its kind, colors or light. Throws `std::runtime_error` when no decoder recognizes the file, when its header declares a side longer than the largest side or when its data does not decode, with the name of the file in the message when the data comes from one, and `std::invalid_argument` for a largest side under 1 or above `Image::kMaxSide`.
    [[nodiscard]] ImageDecoder::Decoded decodePixels(std::span<const std::uint8_t> encoded, int maxSide = Image::kMaxSide, std::string_view file = {}) const;

    // The extensions of the formats that the decoders read, each once, those of the decoders added last first.
    [[nodiscard]] std::vector<std::string> getExtensions() const;

  private:
    // A decoder with the link of its connection, whose state the frame thread changes while other threads decode.
    struct Entry final : core::Connection::Link {
        std::shared_ptr<const ImageDecoder> decoder;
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
    [[nodiscard]] std::vector<std::shared_ptr<const ImageDecoder>> getAnswering() const;

    // Throws `std::runtime_error` when the decoded pixels are not those of the size that the decoder measured.
    static void checkDecoded(const ImageDecoder::Decoded& decoded, const ImageDecoder::Size& size, std::string_view file);

    mutable std::mutex mutex;
    std::vector<std::shared_ptr<Entry>> entries;
};

} // namespace haylen::graphics
