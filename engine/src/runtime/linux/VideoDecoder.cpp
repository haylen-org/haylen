#include "runtime/linux/VideoDecoder.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <exception>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::platform::linux {

VideoDecoder::VideoDecoder(std::shared_ptr<Gstreamer> gstreamer, std::shared_ptr<io::PackageReader> reader, std::string_view filePath) : owner(std::move(gstreamer)), gst(owner->open()), file(std::move(reader)), path(filePath) {
    try {
        build();
        start();
    } catch (...) {
        release();
        throw;
    }
}

VideoDecoder::~VideoDecoder() {
    release();
}

// Stopping the pipeline stops its threads, so no callback reaches the decoder once the pipeline is down.
void VideoDecoder::release() noexcept {
    if (pipeline != nullptr) {
        gst.setState(pipeline, Gstreamer::kStateNull);
    }

    padAdded.disconnect();
    if (bus != nullptr) {
        gst.unrefObject(std::exchange(bus, nullptr));
    }

    if (pipeline != nullptr) {
        gst.unrefObject(std::exchange(pipeline, nullptr));
    }
}

// The source and `decodebin` form the pipeline, which owns every element that joins it, and the branches of the picture and the sound join it as `decodebin` finds their streams.
void VideoDecoder::build() {
    pipeline = gst.sinkObject(gst.newPipeline(nullptr));
    source = addElement("appsrc");
    void* decode = addElement("decodebin");
    if (source == nullptr || decode == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The video \"{}\" could not be played, since GStreamer lacks its base plugins. {}", path, Gstreamer::kInstall));
    }

    gst.setSourceStreamType(source, Gstreamer::kStreamRandomAccess);
    gst.setSourceSize(source, static_cast<std::int64_t>(file->getSize()));
    gst.setSourceCallbacks(source, &callbacks, this, nullptr);
    if (gst.linkElements(source, decode) == 0) {
        throw std::runtime_error(std::format("The video \"{}\" could not be played, since GStreamer could not join its reader to its decoders.", path));
    }

    if (!padAdded.load(gst.handle)) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "Videos play on Linux through GStreamer, whose GObject this system lacks. " + std::string(Gstreamer::kInstall));
    }

    padAdded.connect(decode, Signal::Reference::Borrowed, "pad-added", reinterpret_cast<Signal::Callback>(&VideoDecoder::addPad), this);
    bus = gst.getBus(pipeline);
}

// Makes an element of the factory and adds it to the pipeline, or returns null when the system lacks the factory.
void* VideoDecoder::addElement(const char* factory) {
    void* element = gst.makeElement(factory, nullptr);
    if (element != nullptr) {
        gst.addToBin(pipeline, element);
    }

    return element;
}

// The pipeline pauses on its first picture and sound, which tell their formats, and then plays as fast as the reads take what it decodes, since its sinks wait for no clock.
void VideoDecoder::start() {
    if (gst.setState(pipeline, Gstreamer::kStatePaused) == Gstreamer::kStateChangeFailure) {
        checkPipeline(0);
        throw std::runtime_error(std::format("The video \"{}\" could not be played, since GStreamer could not start decoding it.", path));
    }

    void* message = gst.popMessage(bus, kStartWait, Gstreamer::kMessageError | Gstreamer::kMessageAsyncDone);
    if (message == nullptr) {
        throw std::runtime_error(std::format("The video \"{}\" could not be played, since GStreamer did not start decoding it within {} seconds.", path, kStartWait / 1'000'000'000));
    }

    if (static_cast<const Gstreamer::Message*>(message)->type == Gstreamer::kMessageError) {
        fail(message);
    }

    gst.unrefMiniObject(message);
    readFormats();
    std::int64_t duration = 0;
    if (gst.queryDuration(pipeline, Gstreamer::kFormatTime, &duration) != 0 && duration > 0) {
        info.duration = static_cast<double>(duration) / Gstreamer::kNanoseconds;
    }

    if (gst.setState(pipeline, Gstreamer::kStatePlaying) == Gstreamer::kStateChangeFailure) {
        checkPipeline(0);
        throw std::runtime_error(std::format("The video \"{}\" could not be played, since GStreamer could not play it.", path));
    }
}

// The first picture and sound wait in their sinks, which keep them for the first reads.
void VideoDecoder::readFormats() {
    checkStreaming();
    const Sinks sinks = getSinks();
    if (sinks.picture == nullptr) {
        throw std::runtime_error(std::format("The video \"{}\" could not be played, since it holds no picture.", path));
    }

    void* picture = gst.pullPreroll(sinks.picture, 0);
    if (picture != nullptr) {
        const void* format = gst.getStructure(gst.getSampleCaps(picture), 0);
        gst.getStructureInt(format, "width", &info.width);
        gst.getStructureInt(format, "height", &info.height);
        gst.unrefMiniObject(picture);
    }

    if (info.width <= 0 || info.height <= 0) {
        throw std::runtime_error(std::format("The video \"{}\" could not be played, since its picture has no size.", path));
    }

    readTurn(sinks.picture);
    void* sound = sinks.sound != nullptr ? gst.pullPreroll(sinks.sound, 0) : nullptr;
    if (sound == nullptr) {
        return;
    }

    const void* format = gst.getStructure(gst.getSampleCaps(sound), 0);
    int rate = 0;
    int channels = 0;
    gst.getStructureInt(format, "rate", &rate);
    gst.getStructureInt(format, "channels", &channels);
    gst.unrefMiniObject(sound);
    info.sampleRate = static_cast<std::uint32_t>(std::max(rate, 0));
    info.channels = static_cast<std::uint32_t>(std::clamp(channels, 0, 2));
    hasSound = info.sampleRate != 0 && info.channels != 0;
    soundEnded = !hasSound;
}

// The tag reads as `rotate-90` or `flip-rotate-90`, a mirroring left to right before a clockwise turn in degrees. A pad keeps a tag event for the stream and one for the file, and the one of the stream names the turn.
void VideoDecoder::readTurn(void* sink) {
    void* pad = gst.getStaticPad(sink, "sink");
    for (unsigned int index = 0; void* event = gst.getStickyEvent(pad, Gstreamer::kEventTag, index); ++index) {
        void* tags = nullptr;
        gst.parseTags(event, &tags);
        const char* orientation = nullptr;
        if (tags != nullptr && gst.peekTag(tags, Gstreamer::kOrientationTag, 0, &orientation) != 0 && orientation != nullptr) {
            const std::string_view name = orientation;
            const std::string_view angle = name.substr(name.rfind('-') + 1);
            int degrees = 0;
            std::from_chars(angle.data(), angle.data() + angle.size(), degrees);
            info.mirrored = name.starts_with("flip");
            info.turn = toTurn(degrees);
        }

        gst.unrefMiniObject(event);
    }

    gst.unrefObject(pad);
}

void VideoDecoder::needData(void*, unsigned int length, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<VideoDecoder*>(data)->feed(length); });
}

int VideoDecoder::seekData(void*, std::uint64_t offset, void* data) {
    // clang-format off
    return BoundaryGuard::run(__func__, 0, [&] {
        auto* decoder = static_cast<VideoDecoder*>(data);
        const std::scoped_lock guard(decoder->streaming);
        decoder->readOffset = offset;
        return 1;
    });
    // clang-format on
}

void VideoDecoder::addPad(void*, void* pad, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<VideoDecoder*>(data)->link(pad); });
}

// Hands the demuxer the bytes it asks for at the offset it moved to, and ends the stream at the end of the file or at a read that fails, whose failure the next read of the decoder reports.
void VideoDecoder::feed(unsigned int length) {
    const std::size_t count = readChunk(length);
    if (count == 0) {
        gst.endStream(source);
        return;
    }

    void* buffer = gst.newBuffer(nullptr, count, nullptr);
    gst.fillBuffer(buffer, 0, chunk.data(), count);
    gst.pushBuffer(source, buffer);
}

std::size_t VideoDecoder::readChunk(unsigned int length) {
    const std::scoped_lock guard(streaming);
    chunk.resize(std::min(length, kMostRead));
    try {
        const std::size_t count = file->read(readOffset, std::span(chunk));
        readOffset += count;
        return count;
    } catch (const std::exception& failure) {
        readFailure = core::ExceptionText::describe(failure);
        return 0;
    }
}

// The first stream of pictures and the first stream of sound each join a branch that converts them to the format of its sink, and the other streams stay unlinked, so `decodebin` drops them.
void VideoDecoder::link(void* pad) {
    void* caps = gst.getCurrentCaps(pad);
    if (caps == nullptr) {
        return;
    }

    const std::string_view kind = gst.getStructureName(gst.getStructure(caps, 0));
    const bool picture = kind.starts_with("video/");
    const bool sound = kind.starts_with("audio/");
    gst.unrefMiniObject(caps);

    const Sinks sinks = getSinks();
    if (picture && sinks.picture == nullptr) {
        addBranch("videoconvert", kPictureCaps, kPictureSamples, pad, pictureSink);
    } else if (sound && sinks.sound == nullptr) {
        addBranch("audioconvert", kSoundCaps, kSoundSamples, pad, soundSink);
    }
}

// The pads come one after the other. The branch keeps its sink before anything reaches it, so the thread that waits for the first picture finds it.
void VideoDecoder::addBranch(const char* convertName, const char* caps, unsigned int samples, void* pad, void*& kept) {
    void* convert = addElement(convertName);
    void* sink = addElement("appsink");
    {
        const std::scoped_lock guard(streaming);
        if (convert == nullptr || sink == nullptr) {
            missingElement = convert == nullptr ? convertName : "appsink";
            return;
        }

        kept = sink;
    }

    void* format = gst.capsFromString(caps);
    gst.setSinkCaps(sink, format);
    gst.unrefMiniObject(format);
    gst.setSinkMaxBuffers(sink, samples);
    gst.setSinkSync(sink, 0);
    gst.linkElements(convert, sink);

    void* input = gst.getStaticPad(convert, "sink");
    gst.linkPads(pad, input);
    gst.unrefObject(input);
    gst.syncStateWithParent(sink);
    gst.syncStateWithParent(convert);
}

VideoDecoder::Sinks VideoDecoder::getSinks() {
    const std::scoped_lock guard(streaming);
    return {.picture = pictureSink, .sound = soundSink};
}

// Waits for the next sample of a sink and returns it, or null once the sink took every sample of the stream, and reports an error of the pipeline, a failed read of the file or a decoding that stalled.
void* VideoDecoder::pull(void* sink) {
    for (std::uint64_t waited = 0; waited < kStallWait; waited += kPullStep) {
        void* sample = gst.pullSample(sink, kPullStep);
        if (sample != nullptr) {
            return sample;
        }

        checkPipeline(0);
        if (gst.isSinkAtEnd(sink) != 0) {
            return nullptr;
        }
    }

    throw std::runtime_error(std::format("The video \"{}\" stopped decoding for {} seconds.", path, kStallWait / 1'000'000'000));
}

void VideoDecoder::checkPipeline(std::uint64_t timeout) {
    checkStreaming();
    void* message = gst.popMessage(bus, timeout, Gstreamer::kMessageError);
    if (message != nullptr) {
        fail(message);
    }
}

// A read of the file that failed and an element that the system lacks for a branch end the stream of the pipeline, so they explain the error that the pipeline reports next.
void VideoDecoder::checkStreaming() {
    const std::scoped_lock guard(streaming);
    if (!missingElement.empty()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The video \"{}\" could not be played, since GStreamer lacks the element \"{}\" of its base plugins. {}", path, missingElement, Gstreamer::kInstall));
    }

    if (!readFailure.empty()) {
        throw std::runtime_error(std::format("The video \"{}\" could not be read: {}", path, readFailure));
    }
}

// A plugin that the system lacks for the format of the file makes the video unsupported there, with what to install, and every other error fails this file, unless a failed read or a missing element of a branch caused it.
void VideoDecoder::fail(void* message) {
    Gstreamer::Error* error = nullptr;
    char* debug = nullptr;
    gst.parseError(message, &error, &debug);
    gst.unrefMiniObject(message);
    gst.freeMemory(debug);
    const std::string reason = error != nullptr && error->message != nullptr ? error->message : "";
    const bool missingPlugin = error != nullptr && ((error->domain == gst.coreErrorQuark() && error->code == Gstreamer::kCoreMissingPlugin) || (error->domain == gst.streamErrorQuark() && error->code == Gstreamer::kStreamCodecNotFound));
    const bool noMedia = error != nullptr && error->domain == gst.streamErrorQuark() && error->code == Gstreamer::kStreamTypeNotFound;
    if (error != nullptr) {
        gst.freeError(error);
    }

    checkStreaming();
    if (missingPlugin) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The video \"{}\" could not be played, since this system has no plugin of GStreamer that decodes its format. {}", path, Gstreamer::kInstall));
    }

    if (noMedia) {
        throw std::runtime_error(std::format("The video \"{}\" could not be played, since it is no video file that GStreamer knows.", path));
    }

    throw std::runtime_error(std::format("The video \"{}\" could not be played, since GStreamer stopped with \"{}\".", path, reason));
}

// The rows of RGBA come without padding, since every row of four bytes a pixel is aligned, and the size of the picture is read from every sample, since a stream may change it.
NativeVideoDecoder::Read VideoDecoder::readFrame(Frame& frame) {
    while (true) {
        void* sample = pull(pictureSink);
        if (sample == nullptr) {
            return Read::End;
        }

        void* buffer = gst.getSampleBuffer(sample);
        const auto* header = static_cast<const Gstreamer::Buffer*>(buffer);
        const double time = header->presentationTime == Gstreamer::kNoTime ? 0.0 : static_cast<double>(header->presentationTime) / Gstreamer::kNanoseconds;
        const double ends = header->duration == Gstreamer::kNoTime ? time : time + static_cast<double>(header->duration) / Gstreamer::kNanoseconds;
        if (ends <= seekTarget && header->duration != Gstreamer::kNoTime) {
            gst.unrefMiniObject(sample);
            continue;
        }

        const void* format = gst.getStructure(gst.getSampleCaps(sample), 0);
        int width = 0;
        int height = 0;
        gst.getStructureInt(format, "width", &width);
        gst.getStructureInt(format, "height", &height);
        const std::size_t size = static_cast<std::size_t>(std::max(width, 0)) * static_cast<std::size_t>(std::max(height, 0)) * 4U;
        if (size == 0 || gst.getBufferSize(buffer) < size) {
            gst.unrefMiniObject(sample);
            throw std::runtime_error(std::format("The video \"{}\" gave a picture smaller than its size.", path));
        }

        frame.pixels.resize(size);
        gst.extractBuffer(buffer, 0, frame.pixels.data(), size);
        gst.unrefMiniObject(sample);
        info.width = width;
        info.height = height;
        frame.width = width;
        frame.height = height;
        frame.time = time;
        return Read::Frame;
    }
}

bool VideoDecoder::readAudio(std::vector<float>& samples, double until) {
    while (!soundEnded && soundTime < until) {
        void* sample = pull(soundSink);
        if (sample == nullptr) {
            soundEnded = true;
            break;
        }

        void* buffer = gst.getSampleBuffer(sample);
        const auto* header = static_cast<const Gstreamer::Buffer*>(buffer);
        const std::size_t frames = gst.getBufferSize(buffer) / (sizeof(float) * info.channels);
        decodedSound.resize(frames * info.channels);
        gst.extractBuffer(buffer, 0, decodedSound.data(), decodedSound.size() * sizeof(float));
        const double start = header->presentationTime == Gstreamer::kNoTime ? soundTime : static_cast<double>(header->presentationTime) / Gstreamer::kNanoseconds;
        gst.unrefMiniObject(sample);

        const auto skipped = static_cast<std::size_t>(std::clamp((seekTarget - start) * info.sampleRate, 0.0, static_cast<double>(frames)));
        samples.insert(samples.end(), decodedSound.begin() + static_cast<std::ptrdiff_t>(skipped * info.channels), decodedSound.end());
        soundTime = start + static_cast<double>(frames) / info.sampleRate;
    }

    return !soundEnded;
}

// A flushing seek drops what the sinks hold and decodes from the time it asks for, which the reads then start at.
void VideoDecoder::seek(double seconds) {
    const auto position = static_cast<std::int64_t>(seconds * Gstreamer::kNanoseconds);
    if (gst.seekSimple(pipeline, Gstreamer::kFormatTime, Gstreamer::kSeekFlush | Gstreamer::kSeekAccurate, position) == 0) {
        checkPipeline(0);
        throw std::runtime_error(std::format("The video \"{}\" could not seek to {:.3f} seconds.", path, seconds));
    }

    soundTime = seconds;
    seekTarget = seconds;
    soundEnded = !hasSound;
}

} // namespace haylen::platform::linux
