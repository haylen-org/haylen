#include "runtime/windows/VideoDecoder.hpp"

#include <mfapi.h>
#include <mferror.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <format>
#include <stdexcept>
#include <utility>

#include "runtime/windows/PackageStream.hpp"

namespace haylen::platform::windows {

using Microsoft::WRL::ComPtr;

// Every thread that calls Media Foundation joins the multithreaded apartment of COM and keeps it, and the reference counts of `MFStartup` and `MFShutdown` keep Media Foundation running while a decoder lives.
void VideoDecoder::enterThread() {
    static_cast<void>(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
}

VideoDecoder::VideoDecoder(const std::shared_ptr<MediaFoundation>& foundation, std::shared_ptr<io::PackageReader> file, std::string_view filePath) : owner(foundation), media(owner->open()), path(filePath) {
    enterThread();
    check(media.start(MF_VERSION, MFSTARTUP_NOSOCKET), "Media Foundation did not start");

    try {
        ComPtr<IStream> stream;
        stream.Attach(new PackageStream(std::move(file)));
        ComPtr<IMFByteStream> bytes;
        check(media.createByteStream(stream.Get(), &bytes), "its bytes could not be read");
        ComPtr<IMFAttributes> attributes;
        check(media.createAttributes(&attributes, 1), "the source reader could not be made");
        check(attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE), "the source reader could not be made");
        check(media.createSourceReader(bytes.Get(), attributes.Get(), &reader), "it is no file that this platform plays");
        chooseFormats();
    } catch (...) {
        reader.Reset();
        media.shutdown();
        throw;
    }
}

VideoDecoder::~VideoDecoder() {
    reader.Reset();
    media.shutdown();
}

void VideoDecoder::check(HRESULT result, std::string_view what) const {
    if (FAILED(result)) {
        throw std::runtime_error(std::format("The video \"{}\" could not be played: {}, with the error 0x{:08X} of Media Foundation.", path, what, static_cast<std::uint32_t>(result)));
    }
}

// The picture comes as 32-bit RGB and the sound as floats, and the duration comes from the presentation of the source.
void VideoDecoder::chooseFormats() {
    ComPtr<IMFMediaType> picture;
    check(media.createMediaType(&picture), "the format of its picture could not be made");
    picture->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    picture->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    check(reader->SetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), nullptr, picture.Get()), "it holds no picture that this platform plays");
    readPictureFormat();

    // The format that the file stores tells how far its pictures were turned counterclockwise, which the source reader leaves as they are.
    ComPtr<IMFMediaType> stored;
    if (SUCCEEDED(reader->GetNativeMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), 0, &stored))) {
        info.turn = toTurn(static_cast<int>(MFGetAttributeUINT32(stored.Get(), MF_MT_VIDEO_ROTATION, MFVideoRotationFormat_0)));
    }

    PROPVARIANT duration;
    PropVariantInit(&duration);
    if (SUCCEEDED(reader->GetPresentationAttribute(static_cast<DWORD>(MF_SOURCE_READER_MEDIASOURCE), MF_PD_DURATION, &duration)) && duration.vt == VT_UI8) {
        info.duration = static_cast<double>(duration.uhVal.QuadPart) / kUnitsPerSecond;
    }

    PropVariantClear(&duration);

    ComPtr<IMFMediaType> sound;
    check(media.createMediaType(&sound), "the format of its sound could not be made");
    sound->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    sound->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);

    if (FAILED(reader->SetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), nullptr, sound.Get()))) {
        reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), FALSE);
        soundEnded = true;
        return;
    }

    ComPtr<IMFMediaType> decoded;
    check(reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), &decoded), "the format of its sound is unknown");
    soundChannels = MFGetAttributeUINT32(decoded.Get(), MF_MT_AUDIO_NUM_CHANNELS, 0);
    info.sampleRate = MFGetAttributeUINT32(decoded.Get(), MF_MT_AUDIO_SAMPLES_PER_SECOND, 0);
    info.channels = std::min<std::uint32_t>(soundChannels, 2);
    soundEnded = info.channels == 0 || info.sampleRate == 0;
}

// The decoder settles the size of the picture once it decodes, and announces a new one with the first sample in that size, so the size and the rows are read again whenever the type of the picture changes. A codec stores whole blocks, such as the 1088 rows of a picture of 1080, and the display aperture tells the part of them that shows.
void VideoDecoder::readPictureFormat() {
    ComPtr<IMFMediaType> current;
    check(reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), &current), "the format of its picture is unknown");
    UINT32 width = 0;
    UINT32 height = 0;
    check(MFGetAttributeSize(current.Get(), MF_MT_FRAME_SIZE, &width, &height), "the size of its picture is unknown");
    const UINT32 storedWidth = width;
    storedRows = height;
    shownLeft = 0;
    shownTop = 0;
    MFVideoArea shown{};
    const HRESULT cropped = current->GetBlob(MF_MT_MINIMUM_DISPLAY_APERTURE, reinterpret_cast<UINT8*>(&shown), sizeof(shown), nullptr);
    const bool inside = shown.OffsetX.value >= 0 && shown.OffsetY.value >= 0 && shown.Area.cx > 0 && shown.Area.cy > 0 && shown.Area.cx <= static_cast<LONG>(width) - shown.OffsetX.value && shown.Area.cy <= static_cast<LONG>(height) - shown.OffsetY.value;
    if (SUCCEEDED(cropped) && inside) {
        shownLeft = static_cast<std::size_t>(shown.OffsetX.value);
        shownTop = static_cast<std::size_t>(shown.OffsetY.value);
        width = static_cast<UINT32>(shown.Area.cx);
        height = static_cast<UINT32>(shown.Area.cy);
    }

    info.width = static_cast<int>(width);
    info.height = static_cast<int>(height);
    UINT32 defaultStride = 0;
    stride = SUCCEEDED(current->GetUINT32(MF_MT_DEFAULT_STRIDE, &defaultStride)) ? static_cast<LONG>(defaultStride) : static_cast<long>(storedWidth) * 4;
}

// A stride below zero means the rows come from the bottom up, and 32-bit RGB holds blue, green and red with an unused byte.
NativeVideoDecoder::Read VideoDecoder::readFrame(Frame& frame) {
    enterThread();

    while (true) {
        DWORD flags = 0;
        LONGLONG timestamp = 0;
        ComPtr<IMFSample> sample;
        check(reader->ReadSample(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), 0, nullptr, &flags, &timestamp, &sample), "its picture could not be decoded");
        if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0) {
            return Read::End;
        }

        if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0) {
            readPictureFormat();
        }

        if (!sample) {
            continue;
        }

        LONGLONG duration = 0;
        if (SUCCEEDED(sample->GetSampleDuration(&duration)) && static_cast<double>(timestamp + duration) / kUnitsPerSecond <= seekTarget) {
            continue;
        }

        ComPtr<IMFMediaBuffer> buffer;
        check(sample->ConvertToContiguousBuffer(&buffer), "its picture could not be read");
        BYTE* data = nullptr;
        DWORD length = 0;
        check(buffer->Lock(&data, nullptr, &length), "its picture could not be read");
        const auto width = static_cast<std::size_t>(info.width);
        const auto height = static_cast<std::size_t>(info.height);
        const std::size_t rowBytes = static_cast<std::size_t>(std::abs(stride));
        if (length < rowBytes * storedRows) {
            buffer->Unlock();
            throw std::runtime_error("The video \"" + path + "\" gave a picture smaller than its size.");
        }

        frame.pixels.resize(width * height * 4U);

        for (std::size_t row = 0; row < height; ++row) {
            const std::size_t sourceRow = stride < 0 ? storedRows - 1 - shownTop - row : shownTop + row;
            const BYTE* from = data + sourceRow * rowBytes + shownLeft * 4U;
            std::uint8_t* to = frame.pixels.data() + row * width * 4U;
            for (std::size_t column = 0; column < width; ++column, from += 4, to += 4) {
                to[0] = from[2];
                to[1] = from[1];
                to[2] = from[0];
                to[3] = 255;
            }
        }

        buffer->Unlock();
        frame.width = info.width;
        frame.height = info.height;
        frame.time = static_cast<double>(timestamp) / kUnitsPerSecond;
        return Read::Frame;
    }
}

bool VideoDecoder::readAudio(std::vector<float>& samples, double until) {
    enterThread();

    while (!soundEnded && soundTime < until) {
        DWORD flags = 0;
        LONGLONG timestamp = 0;
        ComPtr<IMFSample> sample;
        check(reader->ReadSample(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), 0, nullptr, &flags, &timestamp, &sample), "its sound could not be decoded");
        if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0) {
            soundEnded = true;
            break;
        }

        if (!sample) {
            continue;
        }

        ComPtr<IMFMediaBuffer> buffer;
        check(sample->ConvertToContiguousBuffer(&buffer), "its sound could not be read");
        BYTE* data = nullptr;
        DWORD length = 0;
        check(buffer->Lock(&data, nullptr, &length), "its sound could not be read");
        const std::size_t frames = length / (sizeof(float) * soundChannels);
        const double start = static_cast<double>(timestamp) / kUnitsPerSecond;
        const auto skipped = static_cast<std::size_t>(std::clamp((seekTarget - start) * info.sampleRate, 0.0, static_cast<double>(frames)));
        for (std::size_t index = skipped; index < frames; ++index) {
            for (std::uint32_t channel = 0; channel < info.channels; ++channel) {
                float value = 0.0F;
                std::memcpy(&value, data + (index * soundChannels + channel) * sizeof(float), sizeof(value));
                samples.push_back(value);
            }
        }

        buffer->Unlock();
        soundTime = start + static_cast<double>(frames) / info.sampleRate;
    }

    return !soundEnded;
}

void VideoDecoder::seek(double seconds) {
    enterThread();
    PROPVARIANT position;
    PropVariantInit(&position);
    position.vt = VT_I8;
    position.hVal.QuadPart = static_cast<LONGLONG>(seconds * kUnitsPerSecond);
    const HRESULT result = reader->SetCurrentPosition(GUID_NULL, position);
    PropVariantClear(&position);
    check(result, "it could not seek");
    soundTime = seconds;
    seekTarget = seconds;
    soundEnded = info.channels == 0;
}

} // namespace haylen::platform::windows
