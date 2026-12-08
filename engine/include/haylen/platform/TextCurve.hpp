#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::platform {

// How large the system draws text of each size, for each family of text, as the sizes in points that text of the sample sizes takes. Some platforms grow large text less than small text, such as Android from version 14, and each text style of Apple platforms has a table of its own, so the UI scales every size of every family by the curve of the platform. A size between two samples takes the line between them, and a size outside the samples keeps the ratio of the nearest one.
class TextCurve final {
  public:
    // The families of text that the type scale of a theme names, which each platform may scale by a curve of its own.
    enum class Family : std::uint8_t {
        Display,
        Headline,
        Title,
        Body,
        Label,
        Caption,
    };

    static constexpr std::size_t kFamilyCount = 6;

    static constexpr std::array<std::pair<std::string_view, Family>, kFamilyCount> kFamilyNames{{
        {"display", Family::Display},
        {"headline", Family::Headline},
        {"title", Family::Title},
        {"body", Family::Body},
        {"label", Family::Label},
        {"caption", Family::Caption},
    }};

    // The sizes in points that a platform measures its curve at, from the small print of captions to the largest titles.
    static constexpr std::array<float, 12> kSampleSizes{8.0F, 10.0F, 12.0F, 14.0F, 16.0F, 18.0F, 20.0F, 24.0F, 30.0F, 36.0F, 48.0F, 100.0F};

    // The curve of a system that draws text at its size.
    constexpr TextCurve() noexcept {
        for (std::array<float, kSampleSizes.size()>& family : sizes) {
            family = kSampleSizes;
        }
    }

    // The curve that grows text of every size and family by the same factor, which a factor that is not positive or not finite leaves at the size of the text.
    [[nodiscard]] static TextCurve uniform(float factor) noexcept;

    [[nodiscard]] static std::optional<Family> familyFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view familyName(Family family) noexcept;

    // Sets the size in points that text of the sample at the index takes in a family, where a size that is not positive or not finite keeps the size of the sample.
    void setSize(Family family, std::size_t sample, float points) noexcept;
    [[nodiscard]] float getSize(Family family, std::size_t sample) const noexcept {
        return sizes[static_cast<std::size_t>(family)][sample];
    }

    // Returns the size in points that text of the size in points takes in a family, where a size that is not a number stays one.
    [[nodiscard]] float apply(Family family, float points) const noexcept;

    // How much larger body text of 16 points draws, the one number that sums the curve up.
    [[nodiscard]] float getFactor() const noexcept {
        return apply(Family::Body, kBodySize) / kBodySize;
    }

    friend bool operator==(const TextCurve&, const TextCurve&) = default;

  private:
    static constexpr float kBodySize = 16.0F;

    std::array<std::array<float, kSampleSizes.size()>, kFamilyCount> sizes{};
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<platform::TextCurve::Family> {
    static std::optional<platform::TextCurve::Family> fromName(std::string_view name) {
        return platform::TextCurve::familyFromName(name);
    }
    static std::string_view name(platform::TextCurve::Family value) {
        return platform::TextCurve::familyName(value);
    }
};

} // namespace haylen::core
