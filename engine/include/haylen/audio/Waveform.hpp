#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace haylen::audio {

class Sound;

// The outline of a sound for drawing it, such as in an editor or a player: its time splits into equal columns, and each column holds the lowest and the highest sample of every channel in it, from -1 to 1 where the sound does not clip.
class Waveform final {
  public:
    struct Column {
        float low = 0.0F;
        float high = 0.0F;
    };

    static constexpr std::size_t kMaxColumns = std::size_t{1} << 16;

    // Reads the whole sound, the samples of a decoded sound or the file of a streamed one in ranges, so it takes long for a long sound and suits a task of the task pool. A streamed sound whose file does not tell its length reads the file twice. A column that no frame falls in, in a sound shorter than its columns, holds 0. Throws `std::invalid_argument` for an empty sound and for columns outside 1 to `kMaxColumns`, and `std::runtime_error` when the file of a streamed sound does not decode.
    [[nodiscard]] static Waveform measure(const Sound& sound, std::size_t columns);

    [[nodiscard]] std::span<const Column> getColumns() const noexcept {
        return columns;
    }

    // The lowest and the highest sample of a share of the sound, from `begin` to `end` as shares of its duration from 0 to 1, over the columns that the share touches.
    [[nodiscard]] Column getRange(double begin, double end) const noexcept;

  private:
    // Takes the samples of frames that start at the frame `first` of a sound of `frames` frames into their columns.
    void add(std::span<const float> samples, std::uint32_t channels, std::uint64_t first, std::uint64_t frames);
    // Puts 0 in the columns that no frame reached.
    void finish() noexcept;

    std::vector<Column> columns;
};

} // namespace haylen::audio
