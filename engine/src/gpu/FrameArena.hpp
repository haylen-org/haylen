#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace haylen::gpu {

// The memory that the CPU writes and the GPU reads within one frame, such as uniforms and the bytes that copies take into buffers and images, in chunks that stay mapped. Each frame in flight takes from chunks of its own, which it writes again from their start once the GPU finished its earlier use, so a frame that writes what the frame before it wrote makes no chunk. A write larger than a chunk takes a chunk of its own size, which stays with its frame like the others, so a frame that writes such a piece again, such as a whole atlas of glyphs, makes none either. The allocator of each device makes and releases a chunk on its graphics API: it names the type `Memory` of a chunk and has `Memory make(std::size_t size)`, `void release(Memory& memory) noexcept` and `static std::byte* getData(const Memory& memory) noexcept`, which gives the memory that the CPU writes the chunk through, or none where the graphics API copies the bytes itself.
template <typename Allocator> class FrameArena final {
  public:
    using Memory = typename Allocator::Memory;

    // Where the bytes of a write go, which stays valid until the arena trims the frame.
    struct Allocation {
        const Memory* memory = nullptr;
        std::size_t offset = 0;
        std::byte* data = nullptr;
    };

    FrameArena(Allocator& owner, std::size_t defaultChunkSize, std::size_t frameCount) : allocator(owner), chunkSize(defaultChunkSize), frames(frameCount) {}

    FrameArena(const FrameArena&) = delete;
    FrameArena& operator=(const FrameArena&) = delete;

    ~FrameArena() {
        for (std::vector<std::unique_ptr<Chunk>>& chunks : frames) {
            for (const std::unique_ptr<Chunk>& made : chunks) {
                allocator.release(made->memory);
            }
        }
    }

    // Starts taking from the chunks of a frame in flight, whose earlier use the GPU finished.
    void begin(std::size_t frame) noexcept {
        current = frame;
        chunk = 0;
        for (const std::unique_ptr<Chunk>& made : frames[current]) {
            made->cursor = 0;
        }
    }

    [[nodiscard]] Allocation allocate(std::size_t size, std::size_t alignment) {
        std::vector<std::unique_ptr<Chunk>>& chunks = frames[current];
        for (; chunk < chunks.size(); ++chunk) {
            Chunk& made = *chunks[chunk];
            const std::size_t offset = (made.cursor + alignment - 1) / alignment * alignment;
            if (offset + size <= made.size) {
                made.cursor = offset + size;
                return made.at(offset);
            }
        }

        // The list holds the room of the chunk before the graphics API makes it, so a chunk that the API made always joins the list. A write larger than a chunk rounds up, so writes that grow a little in every frame fit in it for long.
        const std::size_t madeSize = std::max(std::bit_ceil(size), chunkSize);
        auto added = std::make_unique<Chunk>();
        chunks.reserve(chunks.size() + 1);
        added->memory = allocator.make(madeSize);
        added->data = Allocator::getData(added->memory);
        added->size = madeSize;
        added->cursor = size;
        chunks.push_back(std::move(added));
        chunk = chunks.size() - 1;
        return chunks.back()->at(0);
    }

    // Calls the function with the memory and the bytes of every chunk that the frame wrote, so a graphics API whose memory the CPU does not keep coherent makes them visible to the GPU.
    template <typename Function> void forWritten(Function&& function) const {
        for (const std::unique_ptr<Chunk>& made : frames[current]) {
            if (made->cursor > 0) {
                function(made->memory, made->cursor);
            }
        }
    }

    // Releases the chunks of a frame in flight that its last use left empty, beyond the first, once the GPU finished that use. The chunks keep the cursors of that use until the frame begins again.
    void trim(std::size_t frame) noexcept {
        std::vector<std::unique_ptr<Chunk>>& chunks = frames[frame];
        for (std::size_t index = chunks.size(); index-- > 1;) {
            if (chunks[index]->cursor == 0) {
                allocator.release(chunks[index]->memory);
                chunks.erase(chunks.begin() + static_cast<std::ptrdiff_t>(index));
            }
        }
    }

    // The bytes of the chunks that the last use of each frame left empty, beyond the first chunk of each frame.
    [[nodiscard]] std::size_t getSpareBytes() const noexcept {
        std::size_t spare = 0;
        for (const std::vector<std::unique_ptr<Chunk>>& chunks : frames) {
            for (std::size_t index = 1; index < chunks.size(); ++index) {
                spare += chunks[index]->cursor == 0 ? chunks[index]->size : 0;
            }
        }

        return spare;
    }

  private:
    struct Chunk {
        [[nodiscard]] Allocation at(std::size_t offset) const noexcept {
            return {.memory = &memory, .offset = offset, .data = data != nullptr ? data + offset : nullptr};
        }

        Memory memory{};
        std::byte* data = nullptr;
        std::size_t size = 0;
        std::size_t cursor = 0;
    };

    Allocator& allocator;
    std::size_t chunkSize = 0;
    std::vector<std::vector<std::unique_ptr<Chunk>>> frames;
    std::size_t current = 0;
    std::size_t chunk = 0;
};

} // namespace haylen::gpu
