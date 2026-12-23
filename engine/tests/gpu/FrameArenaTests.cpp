#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <vector>

#include "gpu/FrameArena.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::gpu {

class FrameArenaTest : public testing::Test {
  protected:
    static constexpr std::size_t kChunkSize = 1024;
    static constexpr std::size_t kFrames = 2;

    // Makes chunks in memory of the CPU and counts the chunks that live.
    class Allocator final {
      public:
        struct Memory {
            std::unique_ptr<std::byte[]> bytes;
        };

        Memory make(std::size_t size) {
            ++living;
            return {.bytes = std::make_unique<std::byte[]>(size)};
        }

        void release(Memory& memory) noexcept {
            --living;
            memory.bytes.reset();
        }

        static std::byte* getData(const Memory& memory) noexcept {
            return memory.bytes.get();
        }

        int living = 0;
    };

    // Plays a frame of each slot that writes the sizes, as the frames of a device do once the GPU finished the earlier use of the slot.
    static void playFrames(FrameArena<Allocator>& arena, const std::vector<std::size_t>& sizes) {
        for (std::size_t frame = 0; frame < kFrames; ++frame) {
            arena.begin(frame);
            for (const std::size_t size : sizes) {
                static_cast<void>(arena.allocate(size, 16));
            }
        }
    }

    Allocator allocator;
};

// A frame that writes what the frame of its slot wrote before, a piece larger than a chunk among them, such as a whole atlas of glyphs, makes no chunk.
TEST_F(FrameArenaTest, WritesAgainWithoutAllocating) {
    FrameArena<Allocator> arena(allocator, kChunkSize, kFrames);
    const std::vector<std::size_t> sizes{256, 4 * kChunkSize, 256};
    playFrames(arena, sizes);
    const int made = allocator.living;

    const test::AllocationTracker tracker;
    playFrames(arena, sizes);

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(allocator.living, made);
}

// A write larger than a chunk that grows a little in every frame, such as the records of a world that gains instances, makes a chunk only once its size doubled.
TEST_F(FrameArenaTest, MakesFewChunksForAWriteThatGrowsInEveryFrame) {
    FrameArena<Allocator> arena(allocator, kChunkSize, kFrames);
    for (std::size_t size = kChunkSize + 1; size <= 4 * kChunkSize; size += 16) {
        playFrames(arena, {size});
    }

    EXPECT_EQ(allocator.living, 4);
}

// The writes of a frame land at offsets of the alignment after each other, and a write that a chunk has no room for moves on to the next chunk.
TEST_F(FrameArenaTest, PlacesWritesAtAlignedOffsets) {
    FrameArena<Allocator> arena(allocator, kChunkSize, kFrames);
    arena.begin(0);

    const FrameArena<Allocator>::Allocation first = arena.allocate(10, 16);
    const FrameArena<Allocator>::Allocation second = arena.allocate(10, 16);
    const FrameArena<Allocator>::Allocation third = arena.allocate(kChunkSize - 16, 16);

    EXPECT_EQ(first.offset, 0U);
    EXPECT_EQ(second.offset, 16U);
    EXPECT_EQ(second.memory, first.memory);
    EXPECT_EQ(third.offset, 0U);
    EXPECT_NE(third.memory, first.memory);
    EXPECT_EQ(second.data, first.data + 16);
}

// A trim releases the chunks that the last use of a frame left empty and keeps the first, and the arena counts them as spare until then.
TEST_F(FrameArenaTest, TrimsTheChunksThatTheLastUseLeftEmpty) {
    FrameArena<Allocator> arena(allocator, kChunkSize, kFrames);
    playFrames(arena, {kChunkSize, kChunkSize, kChunkSize});
    playFrames(arena, {16});
    EXPECT_EQ(arena.getSpareBytes(), 4 * kChunkSize);

    arena.trim(0);
    arena.trim(1);

    EXPECT_EQ(arena.getSpareBytes(), 0U);
    EXPECT_EQ(allocator.living, 2);
}

} // namespace haylen::gpu
