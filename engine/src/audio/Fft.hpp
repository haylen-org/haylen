#pragma once

#include <complex>
#include <cstddef>
#include <span>
#include <vector>

namespace haylen::audio {

// The radix-2 fast Fourier transform of one power-of-two size, whose tables it computes once so a transform neither allocates nor computes a sine.
class Fft final {
  public:
    explicit Fft(std::size_t size);

    // Turns the values in place into their spectrum, unscaled. The span holds exactly the size of the transform.
    void forward(std::span<std::complex<float>> values) const noexcept;

  private:
    std::vector<std::size_t> reversed;
    std::vector<std::complex<float>> twiddles;
};

} // namespace haylen::audio
