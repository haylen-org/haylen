#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/audio/MixerClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VideoFile.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {

class Device;
class ExternalTextures;

// A video file that plays into a texture, which sprites, UI images and materials draw like any other, with its sound through the mixer and a bus. The decoder of the platform opens on the I/O pool and decodes ahead of the playback on the task pool, and the frame thread only presents the frame of the current time, so neither decoding nor opening ever holds a frame up. The texture changes once per frame at most. Every method runs on the frame thread, and so does every signal.
class Video final {
  public:
    enum class State : std::uint8_t {
        Loading,
        Ready,
        Failed,
    };

    // The sound plays through the bus of the mixer that `bus` names, which an app without the audio plugin ignores.
    struct Options {
        std::string bus{"music"};
        float volume = 1.0F;
        bool muted = false;
        bool loop = false;
        float rate = 1.0F;

        // Plays as soon as the video is ready.
        bool autoplay = false;

        // Whether the video plays while the engine is paused, for its picture and its sound, where `Inherit` plays as `Pausable`.
        core::ProcessMode processMode = core::ProcessMode::Inherit;

        // A dynamic flat texture that shows the picture in place of one of the video, such as one that repeats and keeps mipmaps, which keeps what it holds until the first frame, or none.
        Texture target{};
    };

    // Opens the decoder on a worker of the I/O pool, which the video releases. It throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` where the platform has no decoder, and throws for a file it cannot decode.
    using Opener = std::function<platform::VideoReaderClient()>;

    static constexpr float kMinimumRate = 0.25F;
    static constexpr float kMaximumRate = 4.0F;

    // How many frames the decoding keeps ready ahead of the playback, which a paused video decodes besides the frame it shows and then stops.
    static constexpr std::size_t kFramesAhead = 4;

    // Throws `std::invalid_argument` for a rate outside `kMinimumRate` to `kMaximumRate`, a volume that is negative or a bus that the mixer does not have. The video loads once `load` hands it the opener of its decoder. With an empty mixer, which an app without the audio plugin has, it plays as a file without a sound track.
    Video(core::JobSystem& jobs, Device& device, ExternalTextures& externalTextures, audio::MixerClient mixer, const Options& options);

    // Stops the sound. Decoding that still runs finishes on its worker and lets go of the decoder there.
    ~Video();

    Video(const Video&) = delete;
    Video& operator=(const Video&) = delete;

    // Opens the decoder of the file on a worker of the I/O pool, once, and holds the file while the video lives.
    void load(std::shared_ptr<VideoFile> file, Opener opener);

    // Fails a video whose file never loaded, such as a file that did not reach the device, with the reason.
    void refuse(std::string reason);

    // Opens the file again with a new decoder at the time the video shows, playing or paused as it was, such as after the file changed in development. A video that failed tries again, and a video that closed or holds no file stays as it is.
    void reopen(Opener opener);

    // Stops the sound and the decoding for good, such as when the owner of the video ends, and a video that closed refuses to play or seek.
    void close();

    // Play from the current time, or from the start once the video ended, and pause where it is. A video that is still loading plays once it is ready.
    void play();
    void pause();

    // Moves the playback to the time in seconds, kept within the video, and shows the frame of that time as soon as it is decoded. Throws `std::invalid_argument` for a time that is not finite.
    void seek(double seconds);

    // Moves the playback to the time in seconds that another clock gives in every frame, such as an animation, around the end for a video that loops and kept within the video otherwise. A step ahead shows the frames that the decoding brings anyway, and a jump seeks, one at a time: a new jump waits for the picture of the one before, so a video that a person scrubs shows its pictures on the way. The video plays on by itself, or stays still, in a frame without a call. Throws as `seek` does.
    void follow(double seconds);

    void setLoop(bool value) noexcept {
        loop = value;
    }
    [[nodiscard]] bool isLooping() const noexcept {
        return loop;
    }

    // Throw `std::invalid_argument` for a rate outside `kMinimumRate` to `kMaximumRate` and for a volume that is negative or not finite, for code that changes both and keeps the video as it is when one is refused.
    static void checkRate(float value);
    static void checkVolume(float value);

    // The speed of the playback, whose sound plays faster and higher or slower and lower with it. Throws `std::invalid_argument` outside `kMinimumRate` to `kMaximumRate`.
    void setRate(float value);
    [[nodiscard]] float getRate() const noexcept {
        return rate;
    }

    // Throws `std::invalid_argument` for a negative volume.
    void setVolume(float value);
    [[nodiscard]] float getVolume() const noexcept {
        return volume;
    }
    void setMuted(bool value);
    [[nodiscard]] bool isMuted() const noexcept {
        return muted;
    }

    [[nodiscard]] State getState() const noexcept {
        return state;
    }

    // Why the video failed, such as a file the platform cannot decode, or empty.
    [[nodiscard]] const std::string& getError() const noexcept {
        return error;
    }

    // The code of the failure that apps compare, `unsupported` where neither the platform nor a plugin has a decoder for the video and `failed` for every other one, or empty.
    [[nodiscard]] std::string_view getErrorCode() const noexcept {
        if (state != State::Failed) {
            return {};
        }

        return unsupported ? "unsupported" : core::Failure::kFailed;
    }

    [[nodiscard]] bool isPlaying() const noexcept {
        return playing;
    }
    // Whether the picture of the time that the video opened at or moved to is still to come, which a paused video waits for too.
    [[nodiscard]] bool isSeeking() const noexcept {
        return seeking;
    }
    [[nodiscard]] bool isClosed() const noexcept {
        return closed;
    }
    [[nodiscard]] bool isEnded() const noexcept {
        return atEnd;
    }

    // The length and the size of the video, which are 0 until it is ready. The size is the one of the upright picture, whichever way the file stores it.
    [[nodiscard]] double getDuration() const noexcept;
    [[nodiscard]] int getWidth() const noexcept;
    [[nodiscard]] int getHeight() const noexcept;
    [[nodiscard]] double getTime() const noexcept {
        return time;
    }
    [[nodiscard]] core::ProcessMode getProcessMode() const noexcept {
        return processMode;
    }

    // The file the video plays, which is empty until its asset loaded.
    [[nodiscard]] const std::shared_ptr<VideoFile>& getFile() const noexcept {
        return file;
    }

    // How many frames the texture showed since the video opened.
    [[nodiscard]] std::uint64_t getFrameCount() const noexcept {
        return frameCount;
    }

    // The texture of the picture, transparent until the first frame shows, which keeps its handle when the video loops or seeks.
    [[nodiscard]] const Texture& getTexture() {
        return picture->getTexture(device);
    }

    // Advances the playback by the real seconds of a frame while `running`, which is whether its process mode runs this frame, presents the frame of the current time and keeps the decoding ahead. The video plugin calls it at the start of every frame.
    void update(double seconds, bool running);

    core::Signal<> ready;
    core::Signal<> ended;
    core::Signal<const std::string&> failed;

  private:
    struct Shared;

    // How far past the frames that wait a followed time stays before the video seeks, and how far behind the frame it shows.
    static constexpr double kFollowAhead = 0.5;
    static constexpr double kFollowBehind = 0.05;

    // How far a decoder with a clock of its own runs from a followed time that moves before it seeks.
    static constexpr double kFollowDrift = 0.25;

    // How many seconds of playback the sound is decoded ahead of the time.
    static constexpr double kSoundAhead = 0.5;

    // How far the time stays behind the sound that the voice read, at least the periods that the output reads at once, and how long the voice reads nothing before the time goes on without it.
    static constexpr double kSoundBehind = 0.05;
    static constexpr double kSoundSilence = 0.25;

    // Decodes on a worker of the task pool the sound that the playback needs, then frames until enough of them wait or the video ends.
    static void decode(const std::shared_ptr<Shared>& shared);

    // Reads the next frame of the decoder upright into the frame, reusing its storage.
    static platform::VideoReaderClient::Read readFrame(const Shared& shared, ExternalTexture::Frame& frame);

    // Appends the samples of the audio up to the time, and returns `false` once the audio ended.
    static bool readAudio(const platform::VideoReaderClient& decoder, std::vector<float>& samples, double until);
    static void pushSound(Shared& shared);

    void open(Opener opener);
    void checkOpen() const;
    void finishOpening(std::string failure);

    // The sentence of a size that a texture of the device cannot hold, or nothing for a size that fits.
    [[nodiscard]] std::string describeOversize(int width, int height) const;
    void fail();
    void present(ExternalTexture::Frame& frame);

    // Whether the decoding reaches a followed time without a seek.
    [[nodiscard]] bool reaches(double seconds) const;
    void jump(double seconds);
    void chase(double target);

    // Ends the jump whose picture arrived and starts the one that waited for it.
    void finishJump();
    void updateClocked();

    // Moves the time of a video that plays by the seconds of a frame, with its sound where it has one.
    void advance(double seconds);

    // The time of the sound that the voice read, or nothing while no sound leads the time.
    [[nodiscard]] std::optional<double> readSoundTime(double seconds);
    void restartSound();
    void stopSound();
    void reachEnd();
    void schedule();

    core::JobSystem& jobs;
    Device& device;
    audio::MixerClient mixer;
    std::shared_ptr<Shared> shared;
    std::shared_ptr<VideoFile> file;
    std::shared_ptr<ExternalTexture> picture;
    core::ScopedConnection pictureEntry;
    HaylenHandle bus{};
    std::string error;
    State state = State::Loading;
    double time = 0.0;

    // The time of the frame that shows, or the time that the video moved to while its picture is still to come.
    double shownTime = 0.0;

    // Whether a jump waits for its picture, the followed time that waits for that jump, and the time followed last, with whether a decoder with a clock of its own runs to follow it in this frame, which a frame without a followed time lacks.
    bool seeking = false;
    std::optional<double> waiting;
    std::optional<double> followed;
    std::optional<bool> followedRuns;
    std::uint64_t frameCount = 0;
    HaylenHandle voice{};

    // Whether a decoder with a clock of its own hands sound that no mixer plays, which the video takes and drops, so it never piles up in the decoder.
    bool dropsSound = false;

    // The frames of the ring that the voice read as of the last frame, the seconds since it read any, those that sound waited for it meanwhile, and whether it reads again after the output held the sound for long.
    std::size_t readFrames = 0;
    double soundSilence = 0.0;
    double soundHeld = 0.0;
    bool soundReturned = false;
    core::ProcessMode processMode;
    float volume;
    float rate;
    bool muted;
    bool loop;
    bool playing;

    // Whether the picture shows in a texture of the owner, which keeps what it holds until the first frame.
    bool targeted;
    bool atEnd = false;
    bool closed = false;
    bool unsupported = false;

    // Whether the video announced that it is ready, which a video that opens its file again does not do twice.
    bool announced = false;
    bool controlledPlaying = false;
    float controlledRate = 0.0F;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::Video::State> : EnumTable<haylen::graphics::Video::State> {
    static constexpr std::array<Entry, 3> kNames{{{"loading", Value::Loading}, {"ready", Value::Ready}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
