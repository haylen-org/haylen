#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "3d/gltf/Diagnostics.hpp"
#include "3d/gltf/ValueMeter.hpp"
#include "haylen/3d/gltf/Document.hpp"

namespace haylen::gltf {

// Decodes the buffer views that the extensions `EXT_meshopt_compression` and `KHR_meshopt_compression` compress, each into its own bytes, after the reader loaded the buffers and before it checks the data of the accessors. It refuses a stream that breaks a rule of the extensions or does not decode, and a buffer view without the extension in a fallback buffer, whose bytes only the decoded streams give.
class MeshoptDecoder final {
  public:
    static void decode(Document& document, ValueMeter& meter, const Diagnostics& diagnostics);

  private:
    static constexpr std::uint8_t kVertexHeader = 0xA0;
    static constexpr std::uint8_t kVertexHeaderVersion1 = 0xA1;
    static constexpr std::uint8_t kTriangleHeader = 0xE1;
    static constexpr std::uint8_t kIndexHeader = 0xD1;

    MeshoptDecoder(Document& target, ValueMeter& valueMeter, const Diagnostics& documentDiagnostics);

    void decodeView(std::size_t view);
    void validate(const BufferView& view, const std::string& owner) const;
    void decodeStream(const BufferView::Compression& compression, std::span<std::uint8_t> target, std::span<const std::uint8_t> source, const std::string& owner) const;
    static void applyFilter(const BufferView::Compression& compression, std::span<std::uint8_t> target);
    // Tells whether a filter decodes the elements of a stream of a mode and a stride, as the extensions define.
    [[nodiscard]] static bool fitsFilter(BufferView::Compression::Filter filter, BufferView::Compression::Mode mode, std::uint32_t stride) noexcept;
    // The first byte of a stream, which names its codec and its version.
    [[nodiscard]] static bool isKnownHeader(const BufferView::Compression& compression, std::uint8_t header) noexcept;

    Document& document;
    ValueMeter& meter;
    const Diagnostics& diagnostics;
};

} // namespace haylen::gltf
