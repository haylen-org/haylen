#include "audio/BinauralPanner.hpp"

#include <algorithm>
#include <bit>
#include <span>
#include <utility>

namespace haylen::audio {

BinauralPanner::BinauralPanner(std::shared_ptr<const HrtfSet> value) : set(std::move(value)), partitions((set->getLength() + kBlock - 1) / kBlock) {
    for (Filter& filter : filters) {
        filter.left.assign(partitions * kSpectrum, {});
        filter.right.assign(partitions * kSpectrum, {});
    }

    leftResponse.assign(partitions * kBlock, 0.0F);
    rightResponse.assign(partitions * kBlock, 0.0F);
    work.assign(kSpectrum, {});
    block.assign(kBlock, 0.0F);
    previous.assign(kBlock, 0.0F);
    history.assign(partitions * kSpectrum, {});
    leftSum.assign(kSpectrum, {});
    rightSum.assign(kSpectrum, {});
    leftFading.assign(kSpectrum, {});
    rightFading.assign(kSpectrum, {});
    leftOut.assign(kBlock, 0.0F);
    rightOut.assign(kBlock, 0.0F);

    // The delay of an ear never passes the length of the responses, and the line holds a block more.
    const std::size_t line = std::bit_ceil(set->getLength() + kBlock + 2);
    leftLine.assign(line, 0.0F);
    rightLine.assign(line, 0.0F);
}

// The responses of each ear split into blocks, each padded to the size of a transform with silence, so the spectrum of each block convolves one block of the input without wrapping around.
void BinauralPanner::place(float azimuth, float elevation, float left, float right) {
    const Placement placement{.azimuth = azimuth, .elevation = elevation, .left = left, .right = right, .binaural = true};
    if (placed == placement) {
        return;
    }

    placed = placement;
    Filter& filter = filters[writing];
    const HrtfSet::Delays delays = set->interpolate(azimuth, elevation, leftResponse, rightResponse);
    for (std::size_t partition = 0; partition < partitions; ++partition) {
        for (int ear = 0; ear < 2; ++ear) {
            const std::vector<float>& response = ear == 0 ? leftResponse : rightResponse;
            std::ranges::fill(work, std::complex<float>{});
            for (std::size_t index = 0; index < kBlock; ++index) {
                work[index] = response[partition * kBlock + index];
            }

            fft.forward(work);
            std::vector<std::complex<float>>& spectra = ear == 0 ? filter.left : filter.right;
            std::ranges::copy(work, spectra.begin() + static_cast<std::ptrdiff_t>(partition * kSpectrum));
        }
    }

    filter.leftDelay = delays.left;
    filter.rightDelay = delays.right;
    filter.leftGain = left;
    filter.rightGain = right;
    publish(filter);
}

// The spectrum of an impulse is 1 at every frequency, so the first block plays the voice as it is and the others add nothing.
void BinauralPanner::balance(float left, float right) {
    const Placement placement{.left = left, .right = right};
    if (placed == placement) {
        return;
    }

    placed = placement;
    Filter& filter = filters[writing];
    std::ranges::fill(filter.left, std::complex<float>{});
    std::ranges::fill(filter.right, std::complex<float>{});
    std::fill_n(filter.left.begin(), kSpectrum, std::complex<float>{1.0F, 0.0F});
    std::fill_n(filter.right.begin(), kSpectrum, std::complex<float>{1.0F, 0.0F});
    filter.leftDelay = 0.0F;
    filter.rightDelay = 0.0F;
    filter.leftGain = left;
    filter.rightGain = right;
    publish(filter);
}

void BinauralPanner::publish(Filter& filter) {
    const auto index = static_cast<std::uint8_t>(&filter - filters.data());
    writing = static_cast<std::uint8_t>(waiting.exchange(static_cast<std::uint8_t>(index | kFresh), std::memory_order_acq_rel) & ~kFresh);
}

// A chain that the voice joins plays the last place at once, without a fade from silence, and starts from silence.
void BinauralPanner::prepare(std::uint32_t sampleRate, std::uint32_t count) {
    channels = count;
    tail = static_cast<float>(kBlock + partitions * kBlock + leftLine.size()) / static_cast<float>(sampleRate);
    if ((waiting.load(std::memory_order_acquire) & kFresh) != 0) {
        const auto incoming = static_cast<std::uint8_t>(waiting.exchange(spare, std::memory_order_acq_rel) & ~kFresh);
        spare = playing;
        playing = incoming;
    }

    std::ranges::fill(block, 0.0F);
    std::ranges::fill(previous, 0.0F);
    std::ranges::fill(history, std::complex<float>{});
    std::ranges::fill(leftOut, 0.0F);
    std::ranges::fill(rightOut, 0.0F);
    std::ranges::fill(leftLine, 0.0F);
    std::ranges::fill(rightLine, 0.0F);
    filled = 0;
    newest = 0;
    lineAt = 0;

    const Filter& filter = filters[playing];
    leftDelay = filter.leftDelay;
    rightDelay = filter.rightDelay;
    leftGain = filter.leftGain;
    rightGain = filter.rightGain;
}

// Every frame plays the output of the block before, so the panner delays the voice by one block.
void BinauralPanner::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const float share = 1.0F / static_cast<float>(channels);
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float* out = output + static_cast<std::size_t>(frame) * channels;
        float mono = 0.0F;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            mono += in[channel];
        }

        block[filled] = mono * share;
        if (channels == 1) {
            out[0] = (leftOut[filled] + rightOut[filled]) * 0.5F;
        } else {
            out[0] = leftOut[filled];
            out[1] = rightOut[filled];
            std::fill(out + 2, out + channels, 0.0F);
        }

        if (++filled == kBlock) {
            filled = 0;
            convolve();
        }
    }
}

// The spectrum of the newest block joins the history, every block of the responses multiplies the spectrum of the input it lines up with, and the last half of the inverse transform is the output of the block. A new filter plays the block a second time and fades into it.
void BinauralPanner::convolve() noexcept {
    newest = (newest + 1) % partitions;
    const std::span<std::complex<float>> spectrum(history.data() + newest * kSpectrum, kSpectrum);
    for (std::size_t index = 0; index < kBlock; ++index) {
        spectrum[index] = previous[index];
        spectrum[kBlock + index] = block[index];
    }

    fft.forward(spectrum);
    std::ranges::copy(block, previous.begin());

    accumulate(filters[playing], leftSum, rightSum);
    fft.inverse(leftSum);
    fft.inverse(rightSum);

    const bool fresh = (waiting.load(std::memory_order_acquire) & kFresh) != 0;
    if (fresh) {
        const auto incoming = static_cast<std::uint8_t>(waiting.exchange(spare, std::memory_order_acq_rel) & ~kFresh);
        spare = playing;
        playing = incoming;
        accumulate(filters[playing], leftFading, rightFading);
        fft.inverse(leftFading);
        fft.inverse(rightFading);
    }

    // The delays and the gains glide to those of the filter that plays now over the block.
    const Filter& target = filters[playing];
    const float step = 1.0F / static_cast<float>(kBlock);
    const float leftDelayStep = (target.leftDelay - leftDelay) * step;
    const float rightDelayStep = (target.rightDelay - rightDelay) * step;
    const float leftGainStep = (target.leftGain - leftGain) * step;
    const float rightGainStep = (target.rightGain - rightGain) * step;
    const std::size_t mask = leftLine.size() - 1;
    for (std::size_t index = 0; index < kBlock; ++index) {
        float left = leftSum[kBlock + index].real();
        float right = rightSum[kBlock + index].real();
        if (fresh) {
            const float share = static_cast<float>(index + 1) * step;
            left += (leftFading[kBlock + index].real() - left) * share;
            right += (rightFading[kBlock + index].real() - right) * share;
        }

        leftLine[lineAt] = left;
        rightLine[lineAt] = right;
        leftDelay += leftDelayStep;
        rightDelay += rightDelayStep;
        leftGain += leftGainStep;
        rightGain += rightGainStep;
        leftOut[index] = readLine(leftLine, lineAt, leftDelay) * leftGain;
        rightOut[index] = readLine(rightLine, lineAt, rightDelay) * rightGain;
        lineAt = (lineAt + 1) & mask;
    }

    leftDelay = target.leftDelay;
    rightDelay = target.rightDelay;
    leftGain = target.leftGain;
    rightGain = target.rightGain;
}

void BinauralPanner::accumulate(const Filter& filter, std::vector<std::complex<float>>& left, std::vector<std::complex<float>>& right) noexcept {
    std::ranges::fill(left, std::complex<float>{});
    std::ranges::fill(right, std::complex<float>{});
    for (std::size_t partition = 0; partition < partitions; ++partition) {
        const std::complex<float>* input = history.data() + ((newest + partitions - partition) % partitions) * kSpectrum;
        const std::complex<float>* leftEar = filter.left.data() + partition * kSpectrum;
        const std::complex<float>* rightEar = filter.right.data() + partition * kSpectrum;
        for (std::size_t bin = 0; bin < kSpectrum; ++bin) {
            const float re = input[bin].real();
            const float im = input[bin].imag();
            left[bin] += std::complex<float>{re * leftEar[bin].real() - im * leftEar[bin].imag(), re * leftEar[bin].imag() + im * leftEar[bin].real()};
            right[bin] += std::complex<float>{re * rightEar[bin].real() - im * rightEar[bin].imag(), re * rightEar[bin].imag() + im * rightEar[bin].real()};
        }
    }
}

// Reads the line the delay in samples before the newest sample, between the two samples around it.
float BinauralPanner::readLine(const std::vector<float>& line, std::size_t at, float delay) noexcept {
    const std::size_t mask = line.size() - 1;
    const auto whole = static_cast<std::size_t>(delay);
    const float fraction = delay - static_cast<float>(whole);
    const float near = line[(at - whole) & mask];
    const float far = line[(at - whole - 1) & mask];
    return near + (far - near) * fraction;
}

} // namespace haylen::audio
