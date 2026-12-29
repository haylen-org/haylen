#include "audio/ReaderSource.hpp"

#include <algorithm>
#include <exception>
#include <functional>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "audio/SampleRules.hpp"
#include "audio/SoundData.hpp"
#include "haylen/audio/Decoder.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::audio {

// What a voice shares with its fills, which may outlive it. A fill writes frames at `written` and the audio thread takes them at `taken`, so each side moves only its own count. A seek of the audio thread raises `generation`, and from then on the audio thread takes nothing until a fill dropped the frames it never took, moved the stream and set `ready` to the generation it served.
struct ReaderSource::Feed {
    // The most bytes that a file holds for one sample, a 64-bit float of a WAV file, which no compressed format exceeds.
    static constexpr std::size_t kMostSampleBytes = 8;

    explicit Feed(const SoundData::Content& sound) : name(sound.name), openStream(sound.openStream), seekable(sound.seekable), channels(sound.channels), sampleRate(sound.sampleRate), length(sound.frames), capacity(std::max<std::size_t>(1, static_cast<std::size_t>(sound.sampleRate * sound.readAhead))), step(std::max<std::size_t>(1, io::PackageReader::kReadyBytes / 2 / (std::size_t{channels} * kMostSampleBytes))), ring(capacity * channels), loopEnd(sound.frames > 0 ? sound.frames : std::numeric_limits<std::uint64_t>::max()) {}

    // Runs on the I/O pool, one fill at a time.
    void fill() {
        const std::uint64_t served = generation.load(std::memory_order_acquire);
        try {
            decode(served);
        } catch (const std::exception& exception) {
            // A failed feed keeps the slot of its fill, so no fill starts after the failure, whatever the frame thread read of the feed before it landed.
            failure = core::ExceptionText::describe(exception);
            failed.store(true, std::memory_order_release);
            return;
        }

        filling.store(false, std::memory_order_release);
    }

    // Where reads cannot wait, a decoder that reached bytes that have not arrived stopped in the middle of its work, so the stream opens again in a later fill and moves to the frame that the voice reached, which a live source cannot do.
    void decode(std::uint64_t served) {
        try {
            decodeFrom(served);
        } catch (const io::PackageReader::Waiting&) {
            if (!seekable) {
                throw;
            }

            stream.reset();
            moving = true;
            waiting.store(true, std::memory_order_release);
        }
    }

    void decodeFrom(std::uint64_t served) {
        if (!stream) {
            stream = openStream();
        }

        if (ready.load(std::memory_order_relaxed) != served) {
            taken.store(written.load(std::memory_order_relaxed), std::memory_order_relaxed);
            position = target.load(std::memory_order_relaxed);
            moving = true;
        }

        if (moving) {
            finished.store(!stream->seek(position), std::memory_order_relaxed);
            moving = false;
        }

        ready.store(served, std::memory_order_release);

        // The fill stops early when the voice seeks again, since the next fill serves the new cursor, and when the bytes that the stream reads next have not arrived, since the next fill finds them, so no worker waits for the network.
        bool wrapped = false;
        while (!finished.load(std::memory_order_relaxed) && generation.load(std::memory_order_relaxed) == served) {
            const std::uint64_t head = written.load(std::memory_order_relaxed);
            const std::size_t room = capacity - static_cast<std::size_t>(head - taken.load(std::memory_order_acquire));
            if (room == 0) {
                return;
            }

            const bool starved = stream->isWaiting();
            waiting.store(starved, std::memory_order_release);
            if (starved) {
                return;
            }

            // A looping voice decodes up to the end of its loop and goes on from its start.
            const bool loops = looping.load(std::memory_order_relaxed);
            const std::uint64_t end = loopEnd.load(std::memory_order_relaxed);
            if (loops && position >= end) {
                if (!restartLoop()) {
                    return;
                }

                continue;
            }

            // Each decode takes at most a step, whose bytes in the file fit half of what `isWaiting` asked about, so the window that the decoder holds and the bytes it reads ahead stay within what arrived.
            const std::size_t offset = ringOffset(head);
            const std::size_t span = std::min({room, capacity - offset, step});
            const std::size_t count = loops ? static_cast<std::size_t>(std::min<std::uint64_t>(span, end - position)) : span;
            const std::span<float> frames = std::span(ring).subspan(offset * channels, count * channels);
            const std::uint64_t decoded = stream->read(frames);
            SampleRules::requireFinite(frames.first(static_cast<std::size_t>(decoded) * channels), name);
            written.store(head + decoded, std::memory_order_release);
            position += decoded;

            if (decoded > 0) {
                wrapped = false;
            }

            if (decoded == count) {
                continue;
            }

            // The file ended before the end of the loop. A looping voice goes on from the start of its loop, unless the loop has no frames.
            if (!loops || wrapped || !restartLoop()) {
                finished.store(true, std::memory_order_release);
                return;
            }

            wrapped = true;
        }
    }

    // A live source cannot move, so a looping voice of it opens the source again.
    bool restartLoop() {
        if (!seekable) {
            stream = openStream();
            position = 0;
            return true;
        }

        position = loopBegin.load(std::memory_order_relaxed);
        moving = true;
        if (!stream->seek(position)) {
            finished.store(true, std::memory_order_release);
            return false;
        }

        moving = false;
        return true;
    }

    // Copies the frames that arrived, at most the count, and returns how many.
    std::size_t take(float* frames, std::size_t count) {
        const std::uint64_t start = taken.load(std::memory_order_relaxed);
        const std::size_t total = std::min(count, static_cast<std::size_t>(written.load(std::memory_order_acquire) - start));
        for (std::size_t copied = 0; copied < total;) {
            const std::size_t offset = ringOffset(start + copied);
            const std::size_t run = std::min(total - copied, capacity - offset);
            std::copy_n(ring.begin() + static_cast<std::ptrdiff_t>(offset * channels), run * channels, frames + copied * channels);
            copied += run;
        }

        taken.store(start + total, std::memory_order_release);
        return total;
    }

    // The place in the ring of a frame of the stream. The counts of the stream take 64 bits, while the ring always fits in memory.
    [[nodiscard]] std::size_t ringOffset(std::uint64_t frame) const noexcept {
        return static_cast<std::size_t>(frame % capacity);
    }

    std::string name;
    std::function<std::unique_ptr<Decoder::Stream>()> openStream;
    std::unique_ptr<Decoder::Stream> stream;
    bool seekable;
    std::uint32_t channels;
    std::uint32_t sampleRate;
    std::uint64_t length;
    std::size_t capacity;
    std::size_t step;
    std::vector<float> ring;
    std::atomic<std::uint64_t> written{0};
    std::atomic<std::uint64_t> taken{0};
    std::atomic<std::uint64_t> generation{0};
    std::atomic<std::uint64_t> ready{0};
    std::atomic<std::uint64_t> target{0};
    std::atomic<bool> finished{false};

    // Why a fill failed, which the frame thread reads once `failed` is set.
    std::string failure;
    std::atomic<bool> failed{false};
    std::atomic<bool> looping{false};
    std::atomic<bool> filling{false};
    std::atomic<bool> waiting{false};
    std::atomic<std::uint64_t> loopBegin{0};
    std::atomic<std::uint64_t> loopEnd;
    std::uint64_t position = 0;

    // Whether the stream must move to the position before it decodes, after a seek of the voice or a stream that opened again.
    bool moving = false;
};

const ma_data_source_vtable ReaderSource::kVtable{&ReaderSource::read, &ReaderSource::seek, &ReaderSource::getFormat, &ReaderSource::getCursor, &ReaderSource::getLength, &ReaderSource::setLooping, MA_DATA_SOURCE_SELF_MANAGED_RANGE_AND_LOOP_POINT};

ReaderSource::ReaderSource(const SoundData::Content& sound) : feed(std::make_shared<Feed>(sound)), left(std::size_t{kLeaveFrames} * sound.channels) {
    ma_data_source_config config = ma_data_source_config_init();
    config.vtable = &kVtable;
    if (ma_data_source_init(&config, get()) != MA_SUCCESS) {
        throw std::runtime_error("A streamed sound could not be prepared for playback.");
    }
}

ReaderSource::~ReaderSource() {
    ma_data_source_uninit(get());
}

void ReaderSource::setLoopRegion(std::uint64_t begin, std::uint64_t end) noexcept {
    feed->loopBegin.store(begin, std::memory_order_relaxed);
    feed->loopEnd.store(end, std::memory_order_relaxed);
}

bool ReaderSource::isBuffering() const noexcept {
    const Feed& state = *feed;
    const bool drained = state.written.load(std::memory_order_acquire) == state.taken.load(std::memory_order_acquire);
    return state.waiting.load(std::memory_order_acquire) && drained && !state.finished.load(std::memory_order_acquire);
}

const std::string* ReaderSource::findFailure() const noexcept {
    return feed->failed.load(std::memory_order_acquire) ? &feed->failure : nullptr;
}

void ReaderSource::Fill::operator()() const {
    feed->fill();
}

ReaderSource::Fill ReaderSource::takeFill() {
    Feed& state = *feed;

    // The counts move while they are read, so the free room is only an estimate, which the next frame corrects.
    const bool moved = state.ready.load(std::memory_order_acquire) != state.generation.load(std::memory_order_acquire);
    const std::uint64_t taken = state.taken.load(std::memory_order_acquire);
    const std::uint64_t buffered = std::min<std::uint64_t>(state.capacity, state.written.load(std::memory_order_acquire) - taken);
    const bool room = !state.finished.load(std::memory_order_acquire) && state.capacity - buffered >= state.capacity / kFillDivisor;
    if ((!moved && !room) || state.filling.exchange(true, std::memory_order_acq_rel)) {
        return {};
    }

    return Fill(feed);
}

// A read takes the frames that arrived and plays silence for the rest, so the voice goes on while a fill runs late, and only a stream whose fill reached the end or failed ends the voice. The resampler of a voice reads ahead of the frame it plays, so a stream that reached its end gives as many frames of silence first, which bring the last frames of the sound out.
ma_result ReaderSource::read(ma_data_source* source, void* frames, ma_uint64 frameCount, ma_uint64* framesRead) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        auto& self = *static_cast<ReaderSource*>(source);
        Feed& state = *self.feed;
        auto* output = static_cast<float*>(frames);
        const auto count = static_cast<std::size_t>(frameCount);
        *framesRead = 0;
        if (state.failed.load(std::memory_order_acquire)) {
            return MA_AT_END;
        }

        std::size_t delivered = 0;
        if (state.ready.load(std::memory_order_acquire) == state.generation.load(std::memory_order_relaxed)) {
            delivered = state.take(output, count);
            ma_uint64 moved = self.cursor.load(std::memory_order_relaxed) + delivered;
            const ma_uint64 begin = state.loopBegin.load(std::memory_order_relaxed);
            const ma_uint64 end = state.loopEnd.load(std::memory_order_relaxed);
            if (state.looping.load(std::memory_order_relaxed) && end > begin && moved >= end) {
                moved = begin + (moved - begin) % (end - begin);
            }

            self.cursor.store(moved, std::memory_order_relaxed);
            self.enter(output, delivered);

            if (delivered < count && state.finished.load(std::memory_order_acquire) && state.written.load(std::memory_order_acquire) == state.taken.load(std::memory_order_relaxed)) {
                const std::size_t silence = std::min<std::size_t>(count - delivered, self.trailing);
                std::fill_n(output + delivered * state.channels, silence * state.channels, 0.0F);
                self.trailing -= static_cast<std::uint32_t>(silence);
                delivered += silence;
                *framesRead = delivered;
                self.leave(output, delivered);
                return delivered == 0 ? MA_AT_END : MA_SUCCESS;
            }
        }

        std::fill(output + delivered * state.channels, output + count * state.channels, 0.0F);
        self.leave(output, count);
        *framesRead = frameCount;
        return MA_SUCCESS;
    });
    // clang-format on
}

// The frames of the new place grow from silence once they arrive.
void ReaderSource::enter(float* frames, std::size_t count) noexcept {
    played = played || count > 0;
    const std::uint32_t channels = feed->channels;
    for (std::size_t index = 0; index < count && entering > 0; ++index, --entering) {
        const float share = 1.0F - static_cast<float>(entering) / static_cast<float>(kLeaveFrames);
        float* const frame = frames + index * channels;
        std::transform(frame, frame + channels, frame, [share](float sample) { return sample * share; });
    }
}

// The frames that the voice still held of the old place fall silent, also while those of the new one have not arrived.
void ReaderSource::leave(float* frames, std::size_t count) noexcept {
    const std::uint32_t channels = feed->channels;
    for (std::size_t index = 0; index < count && leftTaken < leftCount; ++index, ++leftTaken) {
        const float share = 1.0F - static_cast<float>(leftTaken + 1) / static_cast<float>(leftCount);
        const float* const old = left.data() + leftTaken * channels;
        float* const frame = frames + index * channels;
        std::transform(old, old + channels, frame, frame, [share](float leaving, float sample) { return sample + leaving * share; });
    }
}

ma_result ReaderSource::seek(ma_data_source* source, ma_uint64 frame) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        auto& self = *static_cast<ReaderSource*>(source);
        Feed& state = *self.feed;
        if (self.played && state.ready.load(std::memory_order_acquire) == state.generation.load(std::memory_order_relaxed)) {
            self.leftCount = state.take(self.left.data(), kLeaveFrames);
            self.leftTaken = 0;
            self.entering = kLeaveFrames;
        }

        self.cursor.store(frame, std::memory_order_relaxed);
        self.trailing = VoiceResampler::kLookahead;
        state.target.store(frame, std::memory_order_relaxed);
        state.generation.fetch_add(1, std::memory_order_release);
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result ReaderSource::getFormat(ma_data_source* source, ma_format* format, ma_uint32* channels, ma_uint32* sampleRate, ma_channel* channelMap, std::size_t channelMapCapacity) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        const Feed& state = *static_cast<ReaderSource*>(source)->feed;
        *format = ma_format_f32;
        *channels = state.channels;
        *sampleRate = state.sampleRate;
        if (channelMap != nullptr) {
            ma_channel_map_init_standard(ma_standard_channel_map_default, channelMap, channelMapCapacity, state.channels);
        }

        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result ReaderSource::getCursor(ma_data_source* source, ma_uint64* cursor) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        *cursor = static_cast<ReaderSource*>(source)->cursor.load(std::memory_order_relaxed);
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result ReaderSource::getLength(ma_data_source* source, ma_uint64* length) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        *length = static_cast<ReaderSource*>(source)->feed->length;
        return *length > 0 ? MA_SUCCESS : MA_NOT_IMPLEMENTED;
    });
    // clang-format on
}

ma_result ReaderSource::setLooping(ma_data_source* source, ma_bool32 looping) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        static_cast<ReaderSource*>(source)->feed->looping.store(looping == MA_TRUE, std::memory_order_relaxed);
        return MA_SUCCESS;
    });
    // clang-format on
}

} // namespace haylen::audio
