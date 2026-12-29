#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "audio/ReaderSource.hpp"
#include "audio/SoundData.hpp"
#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/net/Http.hpp"
#include "haylen/net/RemoteFile.hpp"
#include "haylen/net/RemoteFiles.hpp"
#include "support/AllocationTracker.hpp"
#include "support/AudioFiles.hpp"
#include "support/ContentServer.hpp"
#include "support/OffFrame.hpp"

namespace haylen::audio {

// Plays sounds of a local server through the mixer. The voices decode on the I/O pool and read only once the bytes of the file arrived, while this thread runs the requests and mixes as the frame thread does.
class RemoteSoundTest : public MixerFixture {
  protected:
    static constexpr std::uint64_t kFrames = std::uint64_t{kRate} * 4;
    static constexpr net::RemoteFile::Options kOptions{.cacheBytes = std::uint64_t{4} << 20, .readAheadBytes = std::uint64_t{64} * 1024, .timeout = std::chrono::seconds(10)};

    void serve(const std::string& name, const std::vector<std::uint8_t>& bytes) {
        served.write(name, std::string(bytes.begin(), bytes.end()));
    }

    [[nodiscard]] std::shared_ptr<net::RemoteFile> open(const std::string& name) {
        return test::OffFrame::run(jobs, [this, name] { return files->open(server.getUrl() + name, kOptions); });
    }

    [[nodiscard]] Sound streamRemote(const std::string& name) {
        return test::OffFrame::run(jobs, [this, name] { return Sound::stream(getDecoders(), files->open(server.getUrl() + name, kOptions)); });
    }

    // Opens the sound as a page does, whose reads never wait, so the opening runs again whenever it reached bytes that had not arrived.
    [[nodiscard]] Sound streamOnPage(const std::string& name) {
        const std::shared_ptr<net::RemoteFile> file = pageFiles->start(server.getUrl() + name, kOptions);
        std::optional<core::Result<Sound>> result;
        // clang-format off
        net::RemoteFile::run<Sound>(file, [file] {
            return Sound::stream(getDecoders(), file);
        }, [&result](core::Result<Sound> value) {
            result = std::move(value);
        }, owner.getLifetime());
        // clang-format on

        EXPECT_TRUE(pumpPage([&result] { return result.has_value(); }));
        if (!result || !result->isOk()) {
            throw std::runtime_error(result ? result->getFailure().message : "The sound did not open in time.");
        }

        return result->getValue();
    }

    // Runs the frames of a page until the condition holds or a deadline passed.
    bool pumpPage(const std::function<bool()>& condition) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (!condition()) {
            if (std::chrono::steady_clock::now() > deadline) {
                return false;
            }

            jobs.getScheduler().poll();
            pageFiles->update();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return true;
    }

    [[nodiscard]] static bool isContinuous(std::span<const std::uint64_t> positions) {
        for (std::size_t index = 1; index < positions.size(); ++index) {
            if (positions[index] != positions[index - 1] + 1) {
                ADD_FAILURE() << "Frame " << positions[index] << " followed frame " << positions[index - 1] << ".";
                return false;
            }
        }

        return true;
    }

    test::TemporaryDirectory& served = folder.emplace();
    const std::filesystem::path caches = served.getPath() / "caches";
    test::ContentServer server{served.getPath()};
    net::Http client{jobs};
    core::LifetimeSource owner;
    std::shared_ptr<net::RemoteFiles> files = std::make_shared<net::RemoteFiles>(net::RemoteFiles::Setup{.jobs = jobs, .client = client, .owner = owner.getLifetime(), .folder = caches, .refusal = {}});
    std::shared_ptr<net::RemoteFiles> pageFiles = std::make_shared<net::RemoteFiles>(net::RemoteFiles::Setup{.jobs = jobs, .client = client, .owner = owner.getLifetime(), .folder = caches, .refusal = {}, .waits = false});
};

// Every format of the engine decodes from the network to the same frames as from the file.
TEST_F(RemoteSoundTest, DecodesEveryFormatOfTheEngineAsItsFile) {
    for (const std::string name : {"notes.opus", "tone.ogg", "notes.ogg", "tone.mp3", "tone.flac"}) {
        SCOPED_TRACE(name);
        const std::vector<std::uint8_t> file = test::AudioFiles::read(name);
        serve(name, file);
        const Sound decoded = decode(file);
        const Sound remote = streamRemote(name);
        EXPECT_EQ(remote.getFrameCount(), decoded.getFrameCount());
        EXPECT_TRUE(remote.isSeekable());

        const std::size_t expected = decoded.getData()->getContent()->samples.size();
        // clang-format off
        const std::vector<float> frames = test::OffFrame::run(jobs, [&remote, expected] {
            const std::unique_ptr<Decoder::Stream> decoder = remote.open();
            std::vector<float> samples(expected + 1024);
            const std::uint64_t count = decoder->read(samples);
            samples.resize(count * decoder->getChannels());
            return samples;
        });
        // clang-format on
        EXPECT_EQ(frames, decoded.getData()->getContent()->samples);
    }
}

// The mix of a voice that ran dry is silent, and the frames it plays after it waited go on from where it stopped.
TEST_F(RemoteSoundTest, PlaysThroughTheMixerAndBuffersWhileTheBytesTravel) {
    serve("music/positions.wav", makePositions(kFrames));
    server.setDelay(100);
    const Sound sound = streamRemote("music/positions.wav");
    std::vector<Mixer::AudioBuffering> changes;
    const core::ScopedConnection buffering(mixer.bufferingChanged.connect([&changes](const Mixer::AudioBuffering& change) { changes.push_back(change); }));
    const Mixer::VoiceId voice = mixer.play(sound);

    const std::vector<std::uint64_t> positions = listen(voice, kFrames);
    ASSERT_EQ(positions.size(), kFrames);
    EXPECT_EQ(positions.front(), 0U);
    EXPECT_TRUE(isContinuous(positions));
    ASSERT_GE(changes.size(), 2U);
    EXPECT_EQ(changes.front().voice, voice);
    EXPECT_TRUE(changes.front().buffering);
    EXPECT_FALSE(changes.back().buffering);
}

TEST_F(RemoteSoundTest, SeeksInsideAndOutsideTheCache) {
    serve("music/positions.wav", makePositions(kFrames));
    const Sound sound = streamRemote("music/positions.wav");
    const Mixer::VoiceId voice = mixer.play(sound);
    ASSERT_EQ(listen(voice, kRate / 4).size(), kRate / 4);

    mixer.setCursor(voice, 3.0F);
    const std::vector<std::uint64_t> later = listen(voice, kRate / 4 + 2048);
    const auto first = std::ranges::find(later, std::uint64_t{3} * kRate + ReaderSource::kLeaveFrames);
    ASSERT_NE(first, later.end());
    EXPECT_TRUE(isContinuous({first, later.end()}));

    mixer.setCursor(voice, 0.1F);
    const std::vector<std::uint64_t> back = listen(voice, kRate / 4 + 2048);
    const auto start = std::ranges::find(back, std::uint64_t{kRate} / 10 + ReaderSource::kLeaveFrames);
    ASSERT_NE(start, back.end());
    EXPECT_TRUE(isContinuous({start, back.end()}));
}

// A page reads no byte before it arrived, so its voices buffer while the bytes travel and seek without waiting.
TEST_F(RemoteSoundTest, PlaysAndSeeksWhereReadsCannotWait) {
    serve("music/positions.wav", makePositions(kFrames));
    server.setDelay(100);
    const Sound sound = streamOnPage("music/positions.wav");
    const Mixer::VoiceId voice = mixer.play(sound);
    const std::vector<std::uint64_t> positions = listen(voice, kRate);
    ASSERT_EQ(positions.size(), kRate);
    EXPECT_EQ(positions.front(), 0U);
    EXPECT_TRUE(isContinuous(positions));

    mixer.setCursor(voice, 3.0F);
    const std::vector<std::uint64_t> later = listen(voice, kRate / 4 + 2048);
    const auto first = std::ranges::find(later, std::uint64_t{3} * kRate + ReaderSource::kLeaveFrames);
    ASSERT_NE(first, later.end());
    EXPECT_TRUE(isContinuous({first, later.end()}));
    EXPECT_TRUE(jobErrors.empty());
}

// The decoder of Ogg Vorbis reads pages of the file to find a frame, so a seek to bytes that have not arrived opens the stream again once they arrived.
TEST_F(RemoteSoundTest, SeeksACompressedSoundToBytesThatHaveNotArrived) {
    serve("notes.ogg", test::AudioFiles::read("notes.ogg"));
    server.setDelay(100);
    const Sound sound = streamOnPage("notes.ogg");
    const Mixer::VoiceId voice = mixer.play(sound);
    const float length = static_cast<float>(sound.getFrameCount()) / static_cast<float>(sound.getSampleRate());
    mixer.setCursor(voice, length * 0.8F);

    std::vector<float> block(kListenBlock * 2);
    // clang-format off
    EXPECT_TRUE(pumpPage([this, voice, &block] {
        mixer.update(0.0F);
        mixer.render(block);
        return mixer.isActive(voice) && std::ranges::any_of(block, [](float sample) { return std::abs(sample) > 0.01F; });
    }));
    // clang-format on
    EXPECT_TRUE(mixer.isActive(voice));
    EXPECT_TRUE(jobErrors.empty());
}

TEST_F(RemoteSoundTest, PlaysTheWholeFileOfAServerThatRefusesRanges) {
    serve("music/positions.wav", makePositions(kFrames));
    server.setIgnoresRanges(true);
    const Sound sound = streamRemote("music/positions.wav");
    EXPECT_TRUE(sound.isSeekable());
    const std::vector<std::uint64_t> positions = listen(mixer.play(sound), kFrames);
    ASSERT_EQ(positions.size(), kFrames);
    EXPECT_TRUE(isContinuous(positions));
}

// A live source tells no length and cannot move, so its voices take no start time and no cursor.
TEST_F(RemoteSoundTest, PlaysALiveSourceWithoutSeeking) {
    serve("radio/positions.wav", makePositions(kFrames));
    server.setLive(true);
    // clang-format off
    const Sound sound = test::OffFrame::run(jobs, [this] {
        const std::string address = server.getUrl() + "radio/positions.wav";
        return Sound::live(getDecoders(), files->open(address, kOptions), [this, address] { return files->open(address, kOptions); });
    });
    // clang-format on
    EXPECT_FALSE(sound.isSeekable());
    EXPECT_EQ(sound.getFrameCount(), 0U);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.startAt = 1.0F})), std::invalid_argument);

    const Mixer::VoiceId voice = mixer.play(sound);
    EXPECT_THROW(mixer.setCursor(voice, 1.0F), std::invalid_argument);
    const std::vector<std::uint64_t> positions = listen(voice, kFrames);
    ASSERT_EQ(positions.size(), kFrames);
    EXPECT_EQ(positions.front(), 0U);
    EXPECT_TRUE(isContinuous(positions));
}

// Once the bytes of a voice arrived, a frame that mixes it asks for nothing new.
TEST_F(RemoteSoundTest, MixesARemoteVoiceWithoutAllocatingInAFrame) {
    serve("music/positions.wav", makePositions(kRate / 2));
    const Sound sound = streamRemote("music/positions.wav");
    const Mixer::VoiceId voice = mixer.play(sound, {.loop = true});
    ASSERT_EQ(listen(voice, kRate).size(), kRate);

    std::vector<float> block(kListenBlock * 2);
    std::size_t allocations = 0;
    {
        const test::AllocationTracker tracker;
        for (int frame = 0; frame < 60; ++frame) {
            mixer.update(0.0F);
            mixer.render(block);
        }

        allocations = tracker.getAllocations();
    }

    EXPECT_EQ(allocations, 0U);
}

} // namespace haylen::audio
