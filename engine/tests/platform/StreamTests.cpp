#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <thread>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

class VideoStreamTest : public ::testing::Test {
  protected:
    // A frame of `width` by `height` pixels whose bytes are the seed, the seed plus 1 and plus 2 and an opaque alpha, with four bytes of padding after every row.
    [[nodiscard]] static std::vector<std::byte> makeFrame(int width, int height, std::uint8_t seed) {
        std::vector<std::byte> frame(getStride(width) * static_cast<std::size_t>(height), std::byte{0xEE});
        for (std::size_t row = 0; row < static_cast<std::size_t>(height); ++row) {
            for (std::size_t column = 0; column < static_cast<std::size_t>(width); ++column) {
                std::byte* pixel = frame.data() + row * getStride(width) + column * 4;
                pixel[0] = std::byte{seed};
                pixel[1] = std::byte{static_cast<std::uint8_t>(seed + 1)};
                pixel[2] = std::byte{static_cast<std::uint8_t>(seed + 2)};
                pixel[3] = std::byte{255};
            }
        }

        return frame;
    }

    // The write of the last upload into the image of the texture, or null when the upload wrote nothing there.
    [[nodiscard]] static const gpu::NullDevice::WrittenRegion* findWrite(test::EngineFixture& fixture, const haylen::graphics::Texture& texture) {
        const std::vector<gpu::NullDevice::WrittenRegion>& writes = fixture.device().getGpu().getLastWrites();
        const auto found = std::ranges::find(writes, texture.getResource()->getImage(), &gpu::NullDevice::WrittenRegion::image);
        return found != writes.end() ? &*found : nullptr;
    }

    // A frame of a buffer of the platform of the size, whose release counts in `releases`.
    [[nodiscard]] static gpu::Device::ExternalFrame makeBuffer(int width, int height, std::atomic<int>& releases) {
        return {.kind = gpu::FrameKind::HardwareBuffer, .handle = 1, .width = width, .height = height, .release = [&releases]() { ++releases; }};
    }

    [[nodiscard]] static std::size_t getStride(int width) {
        return static_cast<std::size_t>(width) * 4 + 4;
    }
};

TEST_F(VideoStreamTest, UploadsOnlyTheNewestFrameAndResizesInPlace) {
    test::EngineFixture fixture;
    fixture.device().getGpu().setRecordingWrites(true);
    haylen::graphics::Device& device = fixture.engine().getGraphics();
    VideoStream stream(VideoStream::Format::Bgra8, 2, 1);
    haylen::graphics::ExternalTexture& picture = *stream.getExternalTexture();
    const haylen::graphics::Texture texture = picture.getTexture(device);
    EXPECT_EQ(texture.getSize(), haylen::math::Vec2(2.0F, 1.0F));
    EXPECT_EQ(picture.getWidth(), 2);
    EXPECT_FALSE(picture.update(device)) << "No frame arrived yet.";

    // Three frames arrive from another thread before the engine looks, and only the newest one reaches the texture, turned from BGRA into RGBA without its padding.
    // clang-format off
    std::thread producer([&stream] {
        for (std::uint8_t seed = 1; seed <= 3; ++seed) {
            const std::vector<std::byte> frame = makeFrame(2, 1, seed);
            stream.push(frame.data(), 2, 1, getStride(2), seed);
        }
    });
    // clang-format on
    producer.join();
    std::vector<double> heard;
    haylen::core::Connection connection = picture.frameReceived.connect([&heard](double timestamp) { heard.push_back(timestamp); });
    EXPECT_TRUE(picture.update(device));
    EXPECT_FALSE(picture.update(device));
    EXPECT_EQ(picture.getFrameCount(), 1U);
    EXPECT_EQ(heard, std::vector<double>{3.0});
    const std::vector<std::uint8_t> newest{5, 4, 3, 255, 5, 4, 3, 255};
    fixture.frames(1);
    const gpu::NullDevice::WrittenRegion* written = findWrite(fixture, texture);
    ASSERT_NE(written, nullptr);
    EXPECT_TRUE(std::ranges::equal(written->pixels, std::as_bytes(std::span(newest))));

    // A frame of another size resizes the texture that every handle shares.
    const std::vector<std::byte> larger = makeFrame(3, 2, 9);
    stream.push(larger.data(), 3, 2, getStride(3), 4.0);
    EXPECT_TRUE(picture.update(device));
    EXPECT_EQ(texture.getSize(), haylen::math::Vec2(3.0F, 2.0F));
    EXPECT_EQ(picture.getWidth(), 3);
    EXPECT_EQ(picture.getHeight(), 2);
    EXPECT_EQ(picture.getTimestamp(), 4.0);

    // An engine that stops lets go of the texture and the listeners, and the next one starts from the newest frame.
    picture.detach();
    EXPECT_EQ(picture.frameReceived.size(), 0U);
    const haylen::graphics::Texture again = picture.getTexture(device);
    EXPECT_NE(again, texture);
    EXPECT_EQ(again.getSize(), haylen::math::Vec2(3.0F, 2.0F));
    fixture.frames(1);
    const gpu::NullDevice::WrittenRegion* first = findWrite(fixture, again);
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(first->pixels.front(), std::byte{11});

    EXPECT_THROW(stream.push(larger.data(), 0, 2, getStride(3), 0.0), std::invalid_argument);
    EXPECT_THROW(stream.push(larger.data(), 3, 2, 8, 0.0), std::invalid_argument);
    EXPECT_THROW(VideoStream(VideoStream::Format::Rgba8, -1, 0), std::invalid_argument);
}

TEST_F(VideoStreamTest, ReachesTheTextureAtTheStartOfTheNextFrame) {
    test::EngineFixture fixture;
    const std::shared_ptr<VideoStream> stream = fixture.engine().getService<haylen::platform::PlatformPlugin>().getStreams().openVideo("stream-tests", "camera", VideoStream::Format::Rgba8, 0, 0);
    fixture.engine().getService<haylen::platform::PlatformPlugin>().watch(fixture.engine(), stream);
    const haylen::graphics::ExternalTexture& picture = *stream->getExternalTexture();
    const haylen::graphics::Texture texture = stream->getExternalTexture()->getTexture(fixture.engine().getGraphics());
    EXPECT_EQ(texture.getSize(), haylen::math::Vec2(1.0F, 1.0F)) << "A stream without a size shows one transparent pixel.";
    fixture.frames(1);

    // clang-format off
    std::thread producer([&stream] {
        for (std::uint8_t seed = 1; seed <= 3; ++seed) {
            const std::vector<std::byte> frame = makeFrame(2, 2, seed);
            stream->push(frame.data(), 2, 2, getStride(2), seed);
        }
    });
    // clang-format on
    producer.join();
    EXPECT_EQ(picture.getFrameCount(), 0U);
    fixture.frames(1);
    EXPECT_EQ(picture.getFrameCount(), 1U);
    EXPECT_EQ(texture.getSize(), haylen::math::Vec2(2.0F, 2.0F));
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWriteBytes, 16U);

    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 0);
}

TEST_F(VideoStreamTest, KeepsWatchedStreamsCurrentWithoutAllocating) {
    test::EngineFixture fixture;
    fixture.engine().getService<haylen::platform::PlatformPlugin>().watch(fixture.engine(), fixture.engine().getService<haylen::platform::PlatformPlugin>().getStreams().openVideo("stream-tests", "allocations", VideoStream::Format::Rgba8, 0, 0));
    fixture.frames(3);
    const test::AllocationTracker tracker;
    fixture.frames(5);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A frame of a buffer of the platform that a thread of the producer pushes shows at the start of the next frame through a conversion on the GPU without an upload, and goes back to the producer once the conversion read it.
TEST_F(VideoStreamTest, ShowsABufferFrameOfAnotherThreadAtTheNextFrame) {
    std::atomic<int> releases = 0;
    test::EngineFixture fixture;
    const std::shared_ptr<VideoStream> stream = fixture.engine().getService<haylen::platform::PlatformPlugin>().getStreams().openVideo("stream-tests", "buffers", VideoStream::Format::Rgba8, 0, 0);
    fixture.engine().getService<haylen::platform::PlatformPlugin>().watch(fixture.engine(), stream);
    const haylen::graphics::Texture texture = stream->getExternalTexture()->getTexture(fixture.engine().getGraphics());
    fixture.frames(1);

    // clang-format off
    std::thread producer([&stream, &releases] {
        for (int frame = 1; frame <= 3; ++frame) {
            stream->push(makeBuffer(640, 480, releases), static_cast<double>(frame));
        }
    });
    // clang-format on
    producer.join();
    EXPECT_EQ(releases.load(), 2) << "The frames that the newest one replaced before the engine took it go back to the producer.";

    fixture.frames(1);
    EXPECT_EQ(stream->getExternalTexture()->getTimestamp(), 3.0);
    EXPECT_EQ(texture.getSize(), haylen::math::Vec2(640.0F, 480.0F));
    EXPECT_TRUE(texture.getResource()->isFrame());
    EXPECT_EQ(fixture.device().getGpu().getFrameImageCount(), 0U);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 0) << "A frame of a buffer reaches the texture without an upload.";
    EXPECT_EQ(releases.load(), 3);

    const std::vector<std::byte> pixels = makeFrame(2, 2, 1);
    stream->push(pixels.data(), 2, 2, getStride(2), 4.0);
    fixture.frames(2);
    EXPECT_FALSE(texture.getResource()->isFrame());
    EXPECT_EQ(releases.load(), 3);
}

// A stream that shows a new frame of a buffer every frame allocates nothing once it warmed up.
TEST_F(VideoStreamTest, ShowsBufferFramesWithoutAllocating) {
    std::atomic<int> releases = 0;
    test::EngineFixture fixture;
    const std::shared_ptr<VideoStream> stream = fixture.engine().getService<haylen::platform::PlatformPlugin>().getStreams().openVideo("stream-tests", "buffer-allocations", VideoStream::Format::Rgba8, 0, 0);
    fixture.engine().getService<haylen::platform::PlatformPlugin>().watch(fixture.engine(), stream);
    // clang-format off
    const auto play = [&fixture, &stream, &releases](int count) {
        for (int frame = 0; frame < count; ++frame) {
            stream->push(makeBuffer(1920, 1080, releases), static_cast<double>(frame));
            fixture.frames(1);
        }
    };
    // clang-format on
    play(5);

    const test::AllocationTracker tracker;
    play(10);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_GE(releases.load(), 10);
}

TEST(PluginStreamsTest, OpensEachStreamOnceByPluginAndName) {
    PluginStreams streams;
    const std::shared_ptr<VideoStream> video = streams.openVideo("stream-tests", "registry", VideoStream::Format::Rgba8, 4, 4);
    EXPECT_EQ(streams.openVideo("stream-tests", "registry", VideoStream::Format::Rgba8, 8, 8), video);
    EXPECT_EQ(streams.findVideo("stream-tests", "registry"), video);
    EXPECT_EQ(video->getExternalTexture()->getWidth(), 4);
    EXPECT_EQ(streams.findVideo("stream-tests", "elsewhere"), nullptr);
    EXPECT_THROW(static_cast<void>(streams.openVideo("stream-tests", "registry", VideoStream::Format::Bgra8, 4, 4)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(streams.openVideo("", "registry", VideoStream::Format::Rgba8, 4, 4)), std::invalid_argument);

    const std::shared_ptr<AudioStream> audio = streams.openAudio("stream-tests", "registry", 16000, 1, AudioStream::Format::Int16, 1600);
    EXPECT_EQ(streams.openAudio("stream-tests", "registry", 16000, 1, AudioStream::Format::Int16, 3200), audio);
    EXPECT_EQ(streams.findAudio("stream-tests", "registry"), audio);
    EXPECT_EQ(audio->getCapacity(), 1600U);
    EXPECT_TRUE(streams.holdsAudio(*audio));
    EXPECT_FALSE(streams.holdsAudio(AudioStream(16000, 1, AudioStream::Format::Int16, 1600)));
    EXPECT_THROW(static_cast<void>(streams.openAudio("stream-tests", "registry", 16000, 2, AudioStream::Format::Int16, 1600)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(streams.openAudio("stream-tests", "", 16000, 1, AudioStream::Format::Int16, 1600)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(streams.openAudio("stream-tests", "silent", 16000, 1, AudioStream::Format::Int16, 0)), std::invalid_argument);
}

} // namespace haylen::platform
