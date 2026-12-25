#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "graphics/SparseTexture.hpp"
#include "graphics/TextureStream.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/math/Rect2D.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics {

// A texture of 2048 by 2048 pixels whose larger levels split into tiles of 128 by 128, 256 of them in the first one and 341 in all, drawn through the null device, which refuses a write into a tile without memory, a tile that takes memory twice and one past the pool.
class SparseTexturesTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kMegabyte = std::size_t{1024} * 1024;
    static constexpr int kSide = 2048;

    void SetUp() override {
        file = std::make_shared<const std::vector<std::uint8_t>>(test::TestFiles::ktxTexture(kSide));
        const std::optional<TextureImage> image = TextureImage::stream(std::make_shared<io::MemoryReader>(file), 0, file->size(), {.mipmaps = true}, device.getGpu().getCapabilities(), "ground.ktx2");
        ASSERT_TRUE(image);
        ground = device.createTexture(*image, {.mipmaps = true});
    }

    // Plays frames that each ask for the part of the texture at its full size, until the condition holds, and checks the budget in each one.
    [[nodiscard]] bool showUntil(const math::Rect2D& part, const std::function<bool()>& condition) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (std::chrono::steady_clock::now() < deadline) {
            device.requestTiles(ground, part, static_cast<float>(kSide));
            playFrame();
            const Device::StreamingStats stats = device.getStreaming();
            EXPECT_LE(stats.bytes, stats.budget);
            if (condition()) {
                return true;
            }

            std::this_thread::yield();
        }

        return false;
    }

    // Whether the frames show a part of the texture with every pixel of it, seen from the middle.
    [[nodiscard]] bool showSharp(const math::Rect2D& part) {
        return showUntil(part, [&] { return readLevel(part.x + part.width / 2.0F, part.y + part.height / 2.0F) == 0; });
    }

    void playFrame() {
        std::vector<gpu::Device::ImageWrite> writes;
        device.gatherUploads(writes);
        if (!writes.empty()) {
            device.getGpu().writeImages(writes);
        }

        device.finishUploads();
        device.getGpu().commit();
        jobs.poll(std::chrono::milliseconds(2));
        device.streamLevels(true);
        device.collectGarbage();
    }

    // The level that a lookup at the texture coordinates may read, or -1 before the sparse image is there.
    [[nodiscard]] int readLevel(float u, float v) const {
        const std::optional<TextureResource::Tiles> tiles = ground.getResource()->getTiles();
        if (!tiles) {
            return -1;
        }

        const int cell = static_cast<int>(v * tiles->height) * tiles->columns + static_cast<int>(u * tiles->width);
        return static_cast<int>(tiles->table[static_cast<std::size_t>(cell / 8)] >> (cell % 8 * 4) & 0xFU);
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    Device device{std::make_unique<gpu::NullDevice>(), jobs};
    std::shared_ptr<const std::vector<std::uint8_t>> file;
    Texture ground;
};

// A surface that shows a corner of a large texture loads the tiles of that corner alone, while the image of the levels stays small. Other corners take the room of the first one once the pool, which holds 72 tiles here, is full.
TEST_F(SparseTexturesTest, LoadsTheTilesOfThePartsThatTheFramesShow) {
    device.setStreamingBudget(kMegabyte * 9);
    ASSERT_TRUE(showSharp({0.05F, 0.05F, 0.1F, 0.1F}));
    EXPECT_GT(readLevel(0.6F, 0.6F), 0);
    EXPECT_EQ(ground.getLoadedLevel(), 5);

    for (const float corner : {0.3F, 0.55F, 0.8F}) {
        ASSERT_TRUE(showSharp({corner, corner, 0.15F, 0.15F}));
    }

    EXPECT_GT(readLevel(0.1F, 0.1F), 0);
}

// A frame that shows more than the pool holds gets every tile of the smaller levels first and then rests, so no tile comes and goes while the view stands still.
TEST_F(SparseTexturesTest, DrawsSofterWhereThePoolIsFullAndRests) {
    device.setStreamingBudget(kMegabyte * 9);
    const math::Rect2D whole{0.0F, 0.0F, 1.0F, 1.0F};
    ASSERT_TRUE(showUntil(whole, [&] { return readLevel(0.9F, 0.9F) == 2 && !device.isStreaming(); }));
    for (int frame = 0; frame < 10; ++frame) {
        ASSERT_TRUE(showUntil(whole, [] { return true; }));
        EXPECT_FALSE(device.isStreaming());
    }

    // A warning of the system takes every tile back with the pool.
    device.releaseLevels(true);
    EXPECT_FALSE(ground.getResource()->getTiles());
    EXPECT_EQ(device.getStreaming().pageBytes, 0U);
}

// A budget too small for a pool leaves the texture to the streaming of its levels.
TEST_F(SparseTexturesTest, StreamsTheLevelsWhereNoPoolFits) {
    device.setStreamingBudget(kMegabyte * 7);
    ASSERT_TRUE(showUntil({0.0F, 0.0F, 0.1F, 0.1F}, [&] { return ground.getLoadedLevel() == 1; }));
    EXPECT_FALSE(ground.getResource()->getTiles());
}

// The pixels of a tile are those of its place in the level, for a tile that the edge of a level cuts too.
TEST_F(SparseTexturesTest, CutsTheTilesOutOfTheRowsOfTheFile) {
    const std::shared_ptr<const TextureStream> stream = TextureStream::open(std::make_shared<io::MemoryReader>(file), 0, file->size(), device.getGpu().getCapabilities(), "ground.ktx2", TextureImage::Sampling::Encoded);
    const std::shared_ptr<SparseTexture> sparse = SparseTexture::make(device.getGpu(), stream);
    ASSERT_TRUE(sparse);

    // The first level holds the random bytes of its side, 4 for each pixel.
    const std::vector<std::uint8_t> level = test::TestFiles::randomBytes(static_cast<std::size_t>(kSide) * kSide * 4, kSide);
    const std::vector<std::size_t> places{16 * 3 + 2, 16 * 3 + 15};
    const std::vector<SparseTexture::Pixels> decoded = sparse->decodeRow(0, 3, places, sparse->readRow(0, 3));
    ASSERT_EQ(decoded.size(), 2U);
    for (std::size_t index = 0; index < places.size(); ++index) {
        const gpu::Device::Region region = decoded[index].region;
        EXPECT_EQ(region.x, static_cast<int>(places[index] % 16) * 128);
        EXPECT_EQ(region.y, 3 * 128);
        for (int row = 0; row < region.height; row += 31) {
            const std::span<const std::byte> found = std::span(decoded[index].bytes).subspan(static_cast<std::size_t>(row) * 128 * 4, 128 * 4);
            const std::span<const std::uint8_t> expected = std::span(level).subspan((static_cast<std::size_t>(region.y + row) * kSide + static_cast<std::size_t>(region.x)) * 4, 128 * 4);
            EXPECT_TRUE(std::ranges::equal(found, std::as_bytes(expected)));
        }
    }
}

} // namespace haylen::graphics
