#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::graphics3d {

// Reads the photometric data of the text of an IES file of LM-63 into the grid of a light profile, treating its bytes as hostile: the keywords before the line `TILT=` stay out, and so do the factors of a tilt that the file includes, while the numbers after it give the photometry, its angles in degrees and its intensities in candela.
class IesReader3D final {
  public:
    // The bounds of a file and the grid that it fills, which `LightProfile3D` declares.
    struct Limits {
        std::size_t maxAngles = 0;
        std::size_t maxValues = 0;
        std::size_t verticalSamples = 0;
        std::size_t horizontalSamples = 0;
    };

    // The peak intensity in candela and the share of it along each direction of the grid.
    struct Profile {
        float peakIntensity = 0.0F;
        std::vector<float> samples;
    };

    // Reads the file into its grid, with the errors of `LightProfile3D::fromIes`.
    [[nodiscard]] static Profile read(std::string_view source, std::string_view name, const Limits& limits);

  private:
    // The photometry of the file, `B` or `C`.
    enum class Type : std::uint8_t {
        B,
        C,
    };

    // The vertical and the horizontal angles of the file in its order, and the intensity of each pair of angles in candela, the vertical angles of one horizontal angle side by side.
    struct Photometry {
        Type type = Type::C;
        std::vector<float> vertical;
        std::vector<float> horizontal;
        std::vector<float> intensities;
    };

    // The range of the horizontal angles of a file of type C, which a horizontal angle of the whole turn folds into.
    struct Fold {
        float first = 0.0F;
        float last = 0.0F;

        [[nodiscard]] float apply(float degrees) const noexcept;
    };

    // The two angles of a list on both sides of an angle, and the share of the way from the lower to the higher.
    struct Between {
        std::size_t low = 0;
        std::size_t high = 0;
        float share = 0.0F;
    };

    // The most angles of a tilt that a file includes.
    static constexpr std::size_t kMaxTiltAngles = 1024;

    IesReader3D(std::string_view source, std::string_view name) noexcept;

    [[nodiscard]] Photometry read(std::size_t maxAngles, std::size_t maxValues);
    void skipKeywords();
    [[nodiscard]] float readNumber(std::string_view what);
    [[nodiscard]] std::size_t readCount(std::string_view what, std::size_t max);
    [[nodiscard]] std::vector<float> readAngles(std::size_t count, float low, float high, std::string_view what);
    [[noreturn]] void fail(const std::string& reason) const;
    [[nodiscard]] static float getIntensity(const Photometry& photometry, float vertical, float horizontal) noexcept;
    [[nodiscard]] static std::optional<Fold> getFold(const std::vector<float>& angles) noexcept;
    [[nodiscard]] static float interpolate(const Photometry& photometry, float vertical, float horizontal) noexcept;
    [[nodiscard]] static Between getBetween(const std::vector<float>& angles, float angle) noexcept;

    std::string_view text;
    std::string_view file;
    std::size_t position = 0;

    // Whether the file follows LM-63-2019, whose factor after the ballast factor is the type of the generation of the file.
    bool generationType = false;
};

} // namespace haylen::graphics3d
