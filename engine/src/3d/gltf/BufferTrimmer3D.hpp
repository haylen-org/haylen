#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"

namespace haylen::gltf {

// Narrows the buffers of a document whose bytes are not read yet to the ranges that its objects read, so what an object left in the file never reaches memory. A buffer view that only whole accessors read holds the bytes between the first and the last of them, a view that nothing reads anymore is empty, and the buffers hold the views that stay next to each other. The buffers of `data:` URIs, whose bytes the document holds already, stay as they are.
class BufferTrimmer3D final {
  public:
    // Bytes of a buffer: where they start in the resource of the buffer, where they go in the narrowed buffer, and how many they are.
    struct Range {
        std::uint64_t source = 0;
        std::uint64_t target = 0;
        std::uint64_t length = 0;
    };

    // Returns the ranges of each buffer to read, in the order of their bytes, and none for the buffers that are not read from a file.
    [[nodiscard]] static std::vector<std::vector<Range>> trim(GltfDocument3D& document);

  private:
    // What reads a buffer view: the range of the accessors that read plain elements of it, and whether something reads all of it.
    struct Use {
        std::uint64_t first = 0;
        std::uint64_t end = 0;
        bool read = false;
        bool whole = false;
    };

    // Ranges closer than this read as one, since a read of its own costs more than the bytes between them.
    static constexpr std::uint64_t kGap = 4096;

    // The boundary that every range keeps, so the elements stay aligned as the file aligned them.
    static constexpr std::uint64_t kAlignment = 8;

    explicit BufferTrimmer3D(GltfDocument3D& target) : document(target), uses(target.bufferViews.size()) {}

    void collect();
    void readWhole(std::size_t view);
    void readElements(const GltfAccessor3D& accessor);
    void narrow();
    [[nodiscard]] static bool holdsStream(const GltfBufferView3D& view, std::size_t buffer, std::uint64_t length) noexcept;
    [[nodiscard]] std::vector<Range> layOut(std::size_t buffer) const;
    void move(std::size_t buffer, const std::vector<Range>& ranges);

    // Lists the views that take bytes of each buffer, for their elements or for their compressed stream.
    void group();
    [[nodiscard]] static std::uint64_t place(const std::vector<Range>& ranges, std::uint64_t offset);

    GltfDocument3D& document;
    std::vector<Use> uses;
    std::vector<std::vector<std::size_t>> viewsOfBuffer;
};

} // namespace haylen::gltf
