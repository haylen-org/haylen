#include "haylen/graphics/ImageComparison.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <span>
#include <stdexcept>

namespace haylen::graphics {

ImageComparison::Result ImageComparison::compare(const Image& actual, const Image& reference, Tolerance tolerance) {
    if (tolerance.channel < 0 || tolerance.channel > 255 || !(tolerance.share >= 0.0F && tolerance.share <= 1.0F)) {
        throw std::invalid_argument("The tolerance of a comparison of images needs a difference of a channel from 0 to 255 and a share of the pixels from 0 to 1.");
    }

    if (!isSameSize(actual, reference)) {
        const std::size_t pixels = std::max(actual.getPixels().size(), reference.getPixels().size()) / 4;
        return {.matches = false, .differing = pixels, .share = 1.0F, .largest = 255, .area = actual.getArea()};
    }

    Result result;
    const std::uint8_t* drawn = actual.getPixels().data();
    const std::uint8_t* wanted = reference.getPixels().data();
    int left = actual.getWidth();
    int top = actual.getHeight();
    int right = 0;
    int bottom = 0;
    for (int y = 0; y < actual.getHeight(); ++y) {
        for (int x = 0; x < actual.getWidth(); ++x, drawn += 4, wanted += 4) {
            const int difference = measure(drawn, wanted);
            result.largest = std::max(result.largest, difference);
            if (difference <= tolerance.channel) {
                continue;
            }

            ++result.differing;
            left = std::min(left, x);
            top = std::min(top, y);
            right = std::max(right, x + 1);
            bottom = std::max(bottom, y + 1);
        }
    }

    if (result.differing > 0) {
        result.share = static_cast<float>(static_cast<double>(result.differing) / static_cast<double>(actual.getPixels().size() / 4));
        result.area = {left, top, right - left, bottom - top};
    }

    result.matches = result.share <= tolerance.share;
    return result;
}

Image ImageComparison::makeDifference(const Image& actual, const Image& reference) {
    if (!isSameSize(actual, reference)) {
        throw std::invalid_argument(std::format("An image of {} by {} pixels has no difference to show against a reference of {} by {}. Give two images of the same size.", actual.getWidth(), actual.getHeight(), reference.getWidth(), reference.getHeight()));
    }

    Image difference(actual.getWidth(), actual.getHeight(), math::Color::black());
    const std::span<const std::uint8_t> drawn = actual.getPixels();
    const std::span<const std::uint8_t> wanted = reference.getPixels();
    const std::span<std::uint8_t> shown = difference.getWritablePixels();
    for (std::size_t pixel = 0; pixel < shown.size(); pixel += 4) {
        std::ranges::fill(shown.subspan(pixel, 3), static_cast<std::uint8_t>(measure(&drawn[pixel], &wanted[pixel])));
    }

    return difference;
}

// The product of a color and its alpha divided by 255 rounds to the nearest step, so opaque pixels compare as they are.
int ImageComparison::measure(const std::uint8_t* actual, const std::uint8_t* reference) noexcept {
    const int drawnAlpha = actual[3];
    const int wantedAlpha = reference[3];
    int largest = std::abs(drawnAlpha - wantedAlpha);
    for (int channel = 0; channel < 3; ++channel) {
        const int product = std::abs(actual[channel] * drawnAlpha - reference[channel] * wantedAlpha);
        largest = std::max(largest, (product + 127) / 255);
    }

    return largest;
}

bool ImageComparison::isSameSize(const Image& actual, const Image& reference) noexcept {
    return actual.getWidth() == reference.getWidth() && actual.getHeight() == reference.getHeight();
}

} // namespace haylen::graphics
