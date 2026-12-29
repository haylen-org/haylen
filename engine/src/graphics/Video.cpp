#include "haylen/graphics/Video.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <format>
#include <limits>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "graphics/PictureTurn.hpp"
#include "haylen/audio/LiveStream.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "haylen/platform/AudioStream.hpp"

namespace haylen::graphics {

using Read = platform::VideoReaderClient::Read;

// What the frame thread and the workers share. The decoder belongs to one worker at a time, which `busy` marks, and to the frame thread alone for a decoder with a clock of its own. A seek starts a new generation, and the work of an older generation goes away unused. The last owner of the state, the video or a worker, releases the decoder.
struct Video::Shared {
    Shared() = default;
    Shared(const Shared&) = delete;
    Shared& operator=(const Shared&) = delete;

    ~Shared() {
        if (decoder.isPresent()) {
            decoder.release();
        }
    }

    std::mutex mutex;
    platform::VideoReaderClient decoder;
    platform::VideoReaderClient::Info info;
    bool opened = false;
    std::optional<core::Failure> failure;

    std::vector<ExternalTexture::Frame> queued;
    std::vector<ExternalTexture::Frame> spare;
    std::uint64_t generation = 0;
    std::optional<double> seekTo;
    bool busy = false;
    bool framesEnded = false;
    bool soundEnded = false;

    // The times that the sound of the current generation starts at and decodes up to, the ring its voice plays with the frames that went into it, and the decoded sound that waits for room in it.
    double soundFrom = 0.0;
    double soundTo = 0.0;
    std::shared_ptr<platform::AudioStream> sound;
    std::size_t pushedFrames = 0;
    std::vector<float> samples;
};

Video::Video(core::JobSystem& jobSystem, Device& graphics, ExternalTextures& externalTextures, audio::MixerClient audioMixer, const Options& options) : jobs(jobSystem), device(graphics), mixer(audioMixer), shared(std::make_shared<Shared>()), picture(options.target.isValid() ? std::make_shared<ExternalTexture>(options.target) : std::make_shared<ExternalTexture>(0, 0)), processMode(options.processMode), volume(options.volume), speed(options.speed), muted(options.muted), loop(options.loop), playing(options.autoplay), targeted(options.target.isValid()) {
    checkSpeed(options.speed);
    checkVolume(options.volume);

    // The sound starts once the video opened, so a bus that the mixer does not have is refused here, where the app asks for it.
    if (mixer.isPresent()) {
        const std::optional<HaylenHandle> found = audio::MixerValues::findBus(mixer, options.bus);
        if (!found) {
            throw std::invalid_argument(std::format("The video plays its sound through the audio bus \"{}\", which does not exist. Add it with \"audio.addBus\" first.", options.bus));
        }

        bus = *found;
    }

    pictureEntry = core::ScopedConnection(externalTextures.add(picture, {}));
}

Video::~Video() {
    release();
}

void Video::release() {
    released = true;
    playing = false;
    stopSound();
    const std::scoped_lock lock(shared->mutex);
    ++shared->generation;
    shared->busy = true;
}

void Video::load(std::shared_ptr<VideoFile> source, Opener opener) {
    file = std::move(source);
    open(std::move(opener));
}

void Video::refuse(core::Failure reason) {
    if (released) {
        return;
    }

    fail(std::move(reason));
}

// The decoder of the old file and the work of its workers go with the old shared state, so nothing of the old file reaches the video once it opens again.
void Video::reopen(Opener opener) {
    if (released || !file) {
        return;
    }

    stopSound();
    {
        const std::scoped_lock lock(shared->mutex);
        ++shared->generation;
        shared->busy = true;
    }
    shared = std::make_shared<Shared>();
    state = State::Loading;
    failure.reset();
    atEnd = false;
    seeking = false;
    waiting.reset();
    controlledPlaying = false;
    controlledSpeed = 0.0F;
    open(std::move(opener));
}

// The worker hands the decoder over through the shared state, which the frame thread reads at its next update, so a video that goes away first leaves the decoder to the worker.
void Video::open(Opener opener) {
    // clang-format off
    jobs.schedule([target = std::weak_ptr<Shared>(shared), opener = std::move(opener)] {
        platform::VideoReaderClient decoder;
        std::optional<core::Failure> refusal;
        try {
            decoder = opener();
        } catch (const core::ContractError& exception) {
            const bool noDecoder = exception.getResult() == HAYLEN_RESULT_UNSUPPORTED;
            refusal = core::Failure{.code = std::string(noDecoder ? kUnsupported : core::Failure::kFailed), .message = exception.what()};
        } catch (const std::exception& exception) {
            refusal = core::Failure{.message = core::ExceptionText::describe(exception)};
        }

        const std::shared_ptr<Shared> alive = target.lock();
        if (!alive) {
            if (decoder.isPresent()) {
                decoder.release();
            }

            return;
        }

        const std::scoped_lock lock(alive->mutex);
        if (decoder.isPresent()) {
            alive->info = PictureTurn::makeUpright(decoder.getInfo());
        }

        alive->decoder = decoder;
        alive->failure = std::move(refusal);
        alive->opened = true;
    }, {.pool = core::JobSystem::Pool::Io});
    // clang-format on
}

void Video::play() {
    checkOpen();
    if (atEnd) {
        setTime(0.0);
    }

    playing = true;

    if (state != State::Ready) {
        return;
    }

    if (voice == 0) {
        restartSound();
    }

    if (voice != 0) {
        mixer.resume(voice);
    }
}

void Video::checkOpen() const {
    if (released) {
        throw std::logic_error("The video was released, so it no longer plays.");
    }
}

void Video::pause() {
    playing = false;

    if (voice != 0) {
        mixer.pause(voice);
    }
}

void Video::setTime(double seconds) {
    checkOpen();
    if (!std::isfinite(seconds)) {
        throw std::invalid_argument("The time of a video must be a finite number of seconds.");
    }

    waiting.reset();
    followed.reset();
    jump(seconds);
}

void Video::jump(double seconds) {
    // A video that loads knows no duration yet, so only the start bounds the time until it opens.
    const double duration = getDuration();
    time = std::max(seconds, 0.0);
    if (duration > 0.0) {
        time = std::min(time, duration);
    }

    shownTime = time;
    atEnd = false;
    seeking = true;

    if (state == State::Ready && shared->info.clocked) {
        shared->decoder.seek(time);
        controlledSpeed = 0.0F;
        return;
    }

    {
        const std::scoped_lock lock(shared->mutex);
        ++shared->generation;
        shared->seekTo = time;
        shared->framesEnded = false;
        shared->soundEnded = false;
        shared->soundFrom = time;
        shared->soundTo = time;
        for (ExternalTexture::Frame& frame : shared->queued) {
            shared->spare.push_back(std::move(frame));
        }

        shared->queued.clear();
    }

    if (state == State::Ready) {
        restartSound();
    }
}

void Video::follow(double seconds) {
    checkOpen();
    if (!std::isfinite(seconds)) {
        throw std::invalid_argument("A video follows a finite number of seconds.");
    }

    const double duration = getDuration();
    double target = std::max(seconds, 0.0);
    if (duration > 0.0) {
        target = loop ? std::fmod(target, duration) : std::min(target, duration);
    }

    const double step = target - followed.value_or(target);
    followedRuns = step > 0.0 && step <= kFollowAhead;
    followed = target;
    chase(target);
}

void Video::chase(double target) {
    if (state != State::Ready) {
        time = target;
        return;
    }

    if (seeking) {
        waiting = target;
    } else if (!reaches(target)) {
        jump(target);
        return;
    }

    // Only a decoder without a clock of its own takes its time from the video.
    if (!shared->info.clocked) {
        time = target;
    }

    atEnd = atEnd && target >= getDuration();
}

// A decoder with a clock of its own tells its time, which a followed time that stands still takes to the frame. Any other decoder brings the frames in their order from the one that shows, which stay near the last one that waits.
bool Video::reaches(double seconds) const {
    if (shared->info.clocked) {
        return std::abs(seconds - time) <= (followedRuns.value_or(false) ? kFollowDrift : kFollowBehind);
    }

    const std::scoped_lock lock(shared->mutex);
    const double newest = shared->queued.empty() ? shownTime : shared->queued.back().timestamp;
    return seconds >= shownTime - kFollowBehind && (shared->framesEnded || seconds <= newest + kFollowAhead);
}

void Video::finishJump() {
    seeking = false;
    if (const std::optional<double> next = std::exchange(waiting, std::nullopt)) {
        chase(*next);
    }
}

void Video::checkSpeed(float value) {
    if (!(value >= kMinimumSpeed && value <= kMaximumSpeed)) {
        throw std::invalid_argument("The speed of a video must be from 0.25 to 4.");
    }
}

void Video::checkVolume(float value) {
    if (!(value >= 0.0F) || !std::isfinite(value)) {
        throw std::invalid_argument("The volume of a video must be zero or positive.");
    }
}

void Video::setSpeed(float value) {
    checkSpeed(value);
    speed = value;
    if (voice != 0) {
        mixer.setPitch(voice, speed);
    }
}

void Video::setVolume(float value) {
    checkVolume(value);
    volume = value;
    if (voice != 0) {
        mixer.setVolume(voice, muted ? 0.0F : volume);
    }
}

void Video::setMuted(bool value) {
    muted = value;
    if (voice != 0) {
        mixer.setVolume(voice, muted ? 0.0F : volume);
    }
}

double Video::getDuration() const noexcept {
    return state == State::Ready ? shared->info.duration : 0.0;
}

int Video::getWidth() const noexcept {
    return state == State::Ready ? shared->info.width : 0;
}

int Video::getHeight() const noexcept {
    return state == State::Ready ? shared->info.height : 0;
}

// A listener of another video may release this one while the frame walks the videos, and a released video does nothing more.
void Video::update(double seconds, bool running) {
    if (released) {
        return;
    }

    if (state == State::Loading) {
        std::unique_lock lock(shared->mutex);
        if (!shared->opened) {
            return;
        }

        std::optional<core::Failure> refusal = shared->failure;
        lock.unlock();

        // A decoder with a clock of its own learns its size after it opens, and a read of a frame meanwhile reports its error.
        if (!refusal && shared->decoder.getInfo().clocked) {
            try {
                if (shared->decoder.getInfo().width == 0) {
                    ExternalTexture::Frame& probe = shared->spare.empty() ? shared->spare.emplace_back() : shared->spare.back();
                    static_cast<void>(readFrame(*shared, probe));
                    return;
                }

                shared->info = PictureTurn::makeUpright(shared->decoder.getInfo());
            } catch (const std::exception& exception) {
                refusal = core::Failure{.message = core::ExceptionText::describe(exception)};
            }
        }

        finishOpening(std::move(refusal));
    }

    if (state != State::Ready) {
        return;
    }

    if (shared->info.clocked) {
        try {
            updateClocked();
        } catch (const std::exception& exception) {
            fail({.message = core::ExceptionText::describe(exception)});
        }

        return;
    }

    std::optional<ExternalTexture::Frame> shown;
    std::optional<core::Failure> broken;
    {
        const std::scoped_lock lock(shared->mutex);
        broken = shared->failure;
    }

    if (broken) {
        fail(std::move(*broken));
        return;
    }

    // The clock stops at the end of the video, where it waits for the decoder to deliver the last frame, so the time never depends on how fast the decoder runs.
    if (playing && running) {
        advance(seconds);
    }

    // The newest frame whose time came shows, and the frames it passed go back to the spare frames. The first frame of a jump shows whatever its time, since a followed time may have moved behind it.
    bool exhausted = false;
    {
        const std::scoped_lock lock(shared->mutex);
        std::size_t passed = seeking && !shared->queued.empty() ? 1 : 0;
        while (passed < shared->queued.size() && shared->queued[passed].timestamp <= time) {
            ++passed;
        }

        if (passed > 0) {
            for (std::size_t index = 0; index + 1 < passed; ++index) {
                shared->spare.push_back(std::move(shared->queued[index]));
            }

            shown = std::move(shared->queued[passed - 1]);
            shared->queued.erase(shared->queued.begin(), shared->queued.begin() + static_cast<std::ptrdiff_t>(passed));
        }

        exhausted = shared->framesEnded && shared->queued.empty();
    }

    if (shown) {
        shownTime = shown->timestamp;
        try {
            present(*shown);
        } catch (const std::exception& exception) {
            broken = core::Failure{.message = core::ExceptionText::describe(exception)};
        }

        const std::scoped_lock lock(shared->mutex);
        shared->spare.push_back(std::move(*shown));
    }

    if (broken) {
        fail(std::move(*broken));
        return;
    }

    if (shown || exhausted) {
        finishJump();
    }

    if (exhausted && !atEnd && time >= shared->info.duration) {
        reachEnd();
    }

    schedule();
}

// The sound plays on the clock of the audio output, which goes on while a frame takes long, so the time follows the sound that the voice read. It moves with the frames in between, since the output reads whole periods, and it never goes back.
void Video::advance(double seconds) {
    const double duration = shared->info.duration;
    const double limit = duration > 0.0 ? duration : std::numeric_limits<double>::infinity();
    const double next = time + seconds * speed;
    const std::optional<double> heard = readSoundTime(seconds);
    if (!heard) {
        time = std::min(next, limit);
        return;
    }

    // The picture went on while the output held the sound for long, so the sound starts again at the picture.
    if (std::exchange(soundReturned, false) && time > *heard) {
        jump(time);
        return;
    }

    const double behind = std::max(kSoundBehind, static_cast<double>(mixer.getOutputLatency())) * speed;
    time = std::min(std::max(time, std::clamp(next, *heard - behind, *heard)), limit);
}

// A sound that ended, or that the voice does not read for a while, gives no time, such as while the system holds the output.
std::optional<double> Video::readSoundTime(double seconds) {
    const std::scoped_lock lock(shared->mutex);
    if (voice == 0 || !shared->sound) {
        return std::nullopt;
    }

    const std::size_t waitingFrames = shared->sound->getBufferedFrames();
    if (shared->soundEnded && waitingFrames == 0 && shared->samples.empty()) {
        return std::nullopt;
    }

    const std::size_t read = shared->pushedFrames - waitingFrames;
    if (read != readFrames) {
        soundReturned = soundHeld >= kSoundSilence;
        readFrames = read;
        soundSilence = 0.0;
        soundHeld = 0.0;
    } else {
        soundSilence += seconds;
        soundHeld = waitingFrames > 0 ? soundHeld + seconds : 0.0;
    }

    if (soundSilence >= kSoundSilence) {
        return std::nullopt;
    }

    return shared->soundFrom + static_cast<double>(read) / shared->info.sampleRate;
}

void Video::finishOpening(std::optional<core::Failure> refusal) {
    if (refusal) {
        fail(std::move(*refusal));
        return;
    }

    // Without a mixer the video plays as a file without a sound track, so nothing decodes its sound and its time follows the frames.
    if (!mixer.isPresent()) {
        dropsSound = shared->info.clocked && shared->info.channels > 0;
        shared->info.channels = 0;
    }

    // A size that the device cannot hold fails the video like a file that its decoder refuses, and the picture takes the size of the video, transparent until its first frame.
    const platform::VideoReaderClient::Info& info = shared->info;
    std::string oversize = describeOversize(info.width, info.height);
    if (!oversize.empty()) {
        fail({.message = std::move(oversize)});
        return;
    }

    // A video that opens its file again keeps showing its last frame until the frame of its time arrives, unless the size changed, and a texture of the owner keeps what it holds.
    const int width = std::max(info.width, 1);
    const int height = std::max(info.height, 1);
    if (!targeted && (!announced || picture->getWidth() != width || picture->getHeight() != height)) {
        ExternalTexture::Frame clear{.pixels = std::vector<std::uint8_t>(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U, 0), .width = width, .height = height};
        picture->push(clear);
    }

    state = State::Ready;

    // The first picture arrives as the picture of a jump does, so a paused video shows it too.
    seeking = true;
    if (time > 0.0) {
        jump(time);
    }

    if (playing) {
        restartSound();
    }

    if (!announced) {
        announced = true;
        ready.emit();
    }

    if (!info.clocked) {
        schedule();
    }
}

void Video::fail(core::Failure reason) {
    state = State::Failed;
    playing = false;
    failure = std::move(reason);
    stopSound();
    failed.emit(*failure);
}

std::string Video::describeOversize(int width, int height) const {
    const int maxSide = device.getMaxTextureSize();
    if (width <= maxSide && height <= maxSide) {
        return {};
    }

    return std::format("The video is {} by {} pixels, larger than the {} pixels that a texture of this GPU holds on each side.", width, height, maxSide);
}

// The picture takes the frame and hands back the storage of an older one, which goes back to the spare frames. A frame larger than the device holds fails the video with the sentence of its size, as a video that opens at that size does.
void Video::present(ExternalTexture::Frame& frame) {
    const std::string oversize = describeOversize(frame.width, frame.height);
    if (!oversize.empty()) {
        throw std::invalid_argument(oversize);
    }

    picture->push(frame);
    ++frameCount;
}

// A decoder with a clock of its own plays by itself, so the video hands it what changed and follows its time, its newest frame and its sound.
void Video::updateClocked() {
    const platform::VideoReaderClient& decoder = shared->decoder;
    const bool runs = std::exchange(followedRuns, std::nullopt).value_or(playing);
    if (runs != controlledPlaying || (runs && speed != controlledSpeed)) {
        controlledPlaying = runs;
        controlledSpeed = speed;
        if (runs) {
            decoder.play(speed);
        } else {
            decoder.pause();
        }
    }

    time = decoder.getTime();
    ExternalTexture::Frame& frame = shared->spare.empty() ? shared->spare.emplace_back() : shared->spare.back();
    const Read read = readFrame(*shared, frame);
    if (read == Read::Frame) {
        shownTime = frame.timestamp;
        present(frame);
        finishJump();
    }

    if (shared->info.channels > 0 && shared->sound) {
        static_cast<void>(readAudio(decoder, shared->samples, time));
        pushSound(*shared);
    } else if (dropsSound) {
        static_cast<void>(readAudio(decoder, shared->samples, time));
        shared->samples.clear();
    }

    if (read == Read::End && playing) {
        reachEnd();
    }
}

void Video::reachEnd() {
    if (loop) {
        setTime(0.0);
        return;
    }

    playing = false;
    atEnd = true;

    if (voice != 0) {
        mixer.pause(voice);
    }

    completed.emit();
}

// Every seek plays the sound of the new time from a new ring and a new voice, which never hears the samples of the old time.
void Video::restartSound() {
    stopSound();
    const platform::VideoReaderClient::Info& info = shared->info;
    if (info.channels == 0 || info.sampleRate == 0) {
        return;
    }

    auto stream = std::make_shared<platform::AudioStream>(info.sampleRate, info.channels, platform::AudioStream::Format::Float32, info.sampleRate);
    {
        const std::scoped_lock lock(shared->mutex);
        shared->sound = stream;
        shared->pushedFrames = 0;
    }
    readFrames = 0;
    soundSilence = 0.0;
    soundHeld = 0.0;
    soundReturned = false;
    audio::MixerClient::PlayOptions options = audio::MixerValues::makePlayOptions(bus);
    options.volume = muted ? 0.0F : volume;
    options.pitch = speed;
    options.processMode = processMode;
    voice = mixer.playStream(audio::LiveStream::lend(stream), options);
    if (!playing) {
        mixer.pause(voice);
    }
}

void Video::stopSound() {
    if (voice != 0) {
        mixer.stop(voice, 0.0F);
        voice = 0;
    }

    const std::scoped_lock lock(shared->mutex);
    shared->sound.reset();
}

// The sound follows the time of the video and not its frames, so it plays on through a frame that shows for long and past the last frame. A half of what decodes ahead gathers for each read.
void Video::schedule() {
    const double ahead = kSoundAhead * std::max(static_cast<double>(speed), 1.0);
    {
        const std::scoped_lock lock(shared->mutex);
        if (shared->busy) {
            return;
        }

        if (!shared->seekTo) {
            pushSound(*shared);
        }

        const bool needsFrames = !shared->framesEnded && shared->queued.size() < kFramesAhead;
        const bool needsSound = shared->info.channels > 0 && !shared->soundEnded && shared->soundTo < time + ahead / 2.0;
        if (!needsFrames && !needsSound) {
            return;
        }

        if (needsSound) {
            shared->soundTo = time + ahead;
        }

        shared->busy = true;
    }
    jobs.schedule([target = shared] { decode(target); });
}

// Exceptions of the decoder fail the video at the next update.
void Video::decode(const std::shared_ptr<Shared>& shared) {
    Shared& state = *shared;
    // The end of the sound belongs to a generation, so a seek that starts a new one meanwhile never hears the end of the old one.
    std::uint64_t generation = 0;
    std::optional<double> target;
    double soundTo = 0.0;
    bool soundEnded = false;
    {
        const std::scoped_lock lock(state.mutex);
        generation = state.generation;
        soundTo = state.soundTo;
        target = std::exchange(state.seekTo, std::nullopt);
        soundEnded = state.soundEnded;
    }
    try {
        if (target) {
            state.decoder.seek(*target);
            state.samples.clear();
        }

        if (state.info.channels > 0 && !soundEnded) {
            soundEnded = !readAudio(state.decoder, state.samples, soundTo);

            const std::scoped_lock lock(state.mutex);
            if (state.generation == generation) {
                state.soundEnded = soundEnded;
                pushSound(state);
            }
        }

        while (true) {
            ExternalTexture::Frame frame;
            {
                const std::scoped_lock lock(state.mutex);
                if (state.generation != generation || state.framesEnded || state.queued.size() >= kFramesAhead) {
                    break;
                }

                if (!state.spare.empty()) {
                    frame = std::move(state.spare.back());
                    state.spare.pop_back();
                }
            }
            const Read read = readFrame(state, frame);

            const std::scoped_lock lock(state.mutex);
            if (state.generation != generation) {
                state.spare.push_back(std::move(frame));
                break;
            }

            if (read != Read::Frame) {
                state.framesEnded = true;
                state.spare.push_back(std::move(frame));
                break;
            }

            state.queued.push_back(std::move(frame));
        }
    } catch (const std::exception& exception) {
        const std::scoped_lock lock(state.mutex);
        state.failure = core::Failure{.message = core::ExceptionText::describe(exception)};
    }

    const std::scoped_lock lock(state.mutex);
    state.busy = false;
}

Read Video::readFrame(const Shared& shared, ExternalTexture::Frame& frame) {
    const platform::VideoReaderClient::Frame read = shared.decoder.readFrame();
    if (read.read != Read::Frame) {
        return read.read;
    }

    PictureTurn::write(shared.info, read, frame);
    frame.timestamp = read.time;
    return read.read;
}

bool Video::readAudio(const platform::VideoReaderClient& decoder, std::vector<float>& samples, double until) {
    const platform::VideoReaderClient::Audio audio = decoder.readAudio(until);
    samples.insert(samples.end(), audio.samples.begin(), audio.samples.end());
    return !audio.ended;
}

// Pushes as much of the decoded sound as the ring takes, in whole frames, and keeps the rest for later.
void Video::pushSound(Shared& shared) {
    if (!shared.sound || shared.samples.empty()) {
        return;
    }

    const std::size_t channels = shared.info.channels;
    const std::size_t whole = shared.samples.size() / channels * channels;
    const std::size_t frames = shared.sound->push(std::span<const float>(shared.samples.data(), whole));
    const std::size_t taken = frames * channels;
    shared.pushedFrames += frames;
    shared.samples.erase(shared.samples.begin(), shared.samples.begin() + static_cast<std::ptrdiff_t>(taken));
}

} // namespace haylen::graphics
