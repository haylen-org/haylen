#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "3d/gltf/ObjectWriter3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Joins the buffers of a document into the one binary chunk of a GLB file. Each buffer moves whole, so its buffer views keep their places inside it, and what the reader decoded from compressed data stays out: the streams of meshoptimizer keep a fallback buffer without bytes, and the buffer views that Draco data filled go, since the file holds the Draco data itself.
class BufferPacker3D final {
  public:
    // Lays the buffers of the document out. Throws `std::invalid_argument` for a buffer view or a stream that reaches past the bytes of its buffer.
    explicit BufferPacker3D(const GltfDocument3D& source);

    // The place of a buffer view in the written file, or nothing for a view of decoded data that the file holds compressed.
    [[nodiscard]] std::optional<std::size_t> findView(std::size_t view) const;

    // Adds the bytes of an image, a video, a sound or a light profile that lay outside the buffers, in a buffer view after those of the document, and returns the place of the view.
    [[nodiscard]] std::size_t add(std::span<const std::uint8_t> bytes);

    [[nodiscard]] core::Json writeViews(ObjectWriter3D& objects) const;

    // Writes the buffer of the binary chunk, which keeps the name and the extras of the first buffer of the document, and the fallback buffers after it.
    [[nodiscard]] core::Json writeBuffers(ObjectWriter3D& objects) const;

    // The extensions without whose decoders the buffer views hold nothing.
    [[nodiscard]] const std::set<std::string>& getRequiredExtensions() const noexcept {
        return required;
    }

    [[nodiscard]] const std::vector<std::uint8_t>& getBytes() const noexcept {
        return bytes;
    }

  private:
    // The buffers start on this boundary, which every component type of glTF fits.
    static constexpr std::size_t kAlignment = 8;

    // Where a buffer of the document lies in the written file: an offset of the binary chunk, or a fallback buffer of its own.
    struct Place {
        std::optional<std::uint64_t> offset;
        std::optional<std::size_t> fallback;
    };

    struct Range {
        std::uint64_t offset = 0;
        std::uint64_t length = 0;
    };

    // A buffer of the document whose bytes stay out, with the extension that decodes them.
    struct Fallback {
        std::size_t buffer = 0;
        std::string extension;
    };

    void checkRanges() const;
    void checkRange(std::size_t view, std::size_t buffer, std::uint64_t offset, std::uint64_t length) const;

    // The buffer views that something besides the accessors of Draco data reads.
    [[nodiscard]] std::set<std::size_t> collectReadViews() const;
    [[nodiscard]] bool isDecoded(std::size_t buffer) const;
    void writeCompression(core::Json& extensions, const GltfBufferView3D::Compression& compression) const;
    std::uint64_t append(std::span<const std::uint8_t> data);

    const GltfDocument3D& document;
    std::vector<Place> places;
    std::vector<Fallback> fallbacks;
    std::vector<std::optional<std::size_t>> views;
    std::size_t viewCount = 0;
    std::vector<Range> added;
    std::set<std::string> required;
    std::vector<std::uint8_t> bytes;
};

} // namespace haylen::gltf
