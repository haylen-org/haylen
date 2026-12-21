#include "audio/Fft.hpp"

#include <bit>
#include <cmath>
#include <numbers>
#include <utility>

namespace haylen::audio {

Fft::Fft(std::size_t size) : reversed(size), twiddles(size / 2) {
    const int bits = std::countr_zero(size);
    for (std::size_t index = 0; index < size; ++index) {
        std::size_t mirrored = 0;
        for (int bit = 0; bit < bits; ++bit) {
            mirrored |= ((index >> bit) & 1U) << (bits - 1 - bit);
        }

        reversed[index] = mirrored;
    }

    for (std::size_t index = 0; index < twiddles.size(); ++index) {
        const double angle = -2.0 * std::numbers::pi * static_cast<double>(index) / static_cast<double>(size);
        twiddles[index] = {static_cast<float>(std::cos(angle)), static_cast<float>(std::sin(angle))};
    }
}

// The values move to their bit-reversed places, then each pass joins pairs of transforms of half the length into one. The products are written out, since the product of `std::complex` checks for infinities in a call of its own.
void Fft::forward(std::span<std::complex<float>> values) const noexcept {
    const std::size_t size = values.size();
    for (std::size_t index = 0; index < size; ++index) {
        if (index < reversed[index]) {
            std::swap(values[index], values[reversed[index]]);
        }
    }

    for (std::size_t length = 2; length <= size; length *= 2) {
        const std::size_t half = length / 2;
        const std::size_t stride = size / length;
        for (std::size_t start = 0; start < size; start += length) {
            for (std::size_t offset = 0; offset < half; ++offset) {
                const std::complex<float> value = values[start + offset + half];
                const std::complex<float> twiddle = twiddles[offset * stride];
                const std::complex<float> odd{value.real() * twiddle.real() - value.imag() * twiddle.imag(), value.real() * twiddle.imag() + value.imag() * twiddle.real()};
                const std::complex<float> even = values[start + offset];
                values[start + offset] = even + odd;
                values[start + offset + half] = even - odd;
            }
        }
    }
}

// The inverse transform is the forward one of the conjugates, conjugated again and divided by the size.
void Fft::inverse(std::span<std::complex<float>> values) const noexcept {
    for (std::complex<float>& value : values) {
        value = std::conj(value);
    }

    forward(values);
    const float scale = 1.0F / static_cast<float>(values.size());
    for (std::complex<float>& value : values) {
        value = std::conj(value) * scale;
    }
}

} // namespace haylen::audio
