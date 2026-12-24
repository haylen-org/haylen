#include "haylen/2d/graphics/Filter2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <stdexcept>

namespace haylen::graphics2d {

// The rows of the next matrix take the result of this one, so the product keeps the fifth column as the offset that this one adds, carried through the next one.
Filter2D::ColorMatrix Filter2D::ColorMatrix::then(const ColorMatrix& next) const noexcept {
    ColorMatrix product;
    for (std::size_t row = 0; row < 4; ++row) {
        for (std::size_t column = 0; column < 5; ++column) {
            float sum = column == 4 ? next.values[row * 5 + 4] : 0.0F;
            for (std::size_t inner = 0; inner < 4; ++inner) {
                sum += next.values[row * 5 + inner] * values[inner * 5 + column];
            }

            product.values[row * 5 + column] = sum;
        }
    }

    return product;
}

math::Color Filter2D::ColorMatrix::apply(math::Color color) const noexcept {
    const std::array<float, 4> input{color.r, color.g, color.b, color.a};
    std::array<float, 4> output{};
    for (std::size_t row = 0; row < 4; ++row) {
        float sum = values[row * 5 + 4];
        for (std::size_t column = 0; column < 4; ++column) {
            sum += values[row * 5 + column] * input[column];
        }

        output[row] = std::clamp(sum, 0.0F, 1.0F);
    }

    return {output[0], output[1], output[2], output[3]};
}

bool Filter2D::ColorMatrix::isIdentity() const noexcept {
    return *this == ColorMatrix{};
}

void Filter2D::add(const Function& function) {
    const bool unit = function.kind == Kind::Grayscale || function.kind == Kind::Invert || function.kind == Kind::Sepia;
    const bool signedAmount = function.kind == Kind::HueRotate || function.kind == Kind::ColorMatrix;
    if (!std::isfinite(function.amount) || (!signedAmount && function.amount < 0.0F) || (unit && function.amount > 1.0F)) {
        throw std::invalid_argument(std::format("The filter function \"{}\" needs an amount of zero or more{}.", core::EnumNames<Kind>::name(function.kind), unit ? ", up to 1" : ""));
    }

    if (function.map && function.kind != Kind::Blur) {
        throw std::invalid_argument(std::format("The filter function \"{}\" takes no map. Only the function \"blur\" changes over the group by a map.", core::EnumNames<Kind>::name(function.kind)));
    }

    if (function.map) {
        if (blurMap) {
            throw std::invalid_argument("A filter takes one progressive blur. Draw the group inside another group to give it a second one.");
        }

        function.map->check();
        blurMap = function.map;
        return;
    }

    if (function.kind == Kind::Blur) {
        blur = std::sqrt(blur * blur + function.amount * function.amount);
        return;
    }

    if (function.kind == Kind::DropShadow) {
        const DropShadow& shadow = function.shadow;
        if (!(shadow.blur >= 0.0F) || !std::isfinite(shadow.blur) || !std::isfinite(shadow.offset.x) || !std::isfinite(shadow.offset.y)) {
            throw std::invalid_argument("A drop shadow needs a finite offset and a blur of zero or more.");
        }

        if (dropShadow) {
            throw std::invalid_argument("A filter takes one drop shadow. Draw the group inside another group to give it a second one.");
        }

        dropShadow = shadow;
        return;
    }

    if (function.kind == Kind::ColorMatrix && !std::ranges::all_of(function.matrix.values, [](float value) { return std::isfinite(value); })) {
        throw std::invalid_argument("A color matrix needs 20 finite numbers.");
    }

    colors = colors.then(getMatrix(function));
}

void Filter2D::dropBlurs() noexcept {
    blur = 0.0F;
    blurMap.reset();
    if (dropShadow) {
        dropShadow->blur = 0.0F;
    }
}

Filter2D Filter2D::fold(std::span<const Function> functions) {
    Filter2D filter;
    for (const Function& function : functions) {
        filter.add(function);
    }

    return filter;
}

// The matrices of the color functions are those of the filter effects of the web, which work on straight colors in the sRGB space.
Filter2D::ColorMatrix Filter2D::getMatrix(const Function& function) noexcept {
    const float amount = function.amount;
    const float rest = 1.0F - amount;
    switch (function.kind) {
    case Kind::Brightness:
        return {{amount, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, amount, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, amount, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}};
    case Kind::Contrast: {
        const float offset = 0.5F - 0.5F * amount;
        return {{amount, 0.0F, 0.0F, 0.0F, offset, 0.0F, amount, 0.0F, 0.0F, offset, 0.0F, 0.0F, amount, 0.0F, offset, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}};
    }
    case Kind::Saturate:
        return {{0.213F + 0.787F * amount, 0.715F - 0.715F * amount, 0.072F - 0.072F * amount, 0.0F, 0.0F, 0.213F - 0.213F * amount, 0.715F + 0.285F * amount, 0.072F - 0.072F * amount, 0.0F, 0.0F, 0.213F - 0.213F * amount, 0.715F - 0.715F * amount, 0.072F + 0.928F * amount, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}};
    case Kind::Grayscale:
        return {{0.2126F + 0.7874F * rest, 0.7152F - 0.7152F * rest, 0.0722F - 0.0722F * rest, 0.0F, 0.0F, 0.2126F - 0.2126F * rest, 0.7152F + 0.2848F * rest, 0.0722F - 0.0722F * rest, 0.0F, 0.0F, 0.2126F - 0.2126F * rest, 0.7152F - 0.7152F * rest, 0.0722F + 0.9278F * rest, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}};
    case Kind::Sepia:
        return {{0.393F + 0.607F * rest, 0.769F - 0.769F * rest, 0.189F - 0.189F * rest, 0.0F, 0.0F, 0.349F - 0.349F * rest, 0.686F + 0.314F * rest, 0.168F - 0.168F * rest, 0.0F, 0.0F, 0.272F - 0.272F * rest, 0.534F - 0.534F * rest, 0.131F + 0.869F * rest, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}};
    case Kind::Invert: {
        const float scale = 1.0F - 2.0F * amount;
        return {{scale, 0.0F, 0.0F, 0.0F, amount, 0.0F, scale, 0.0F, 0.0F, amount, 0.0F, 0.0F, scale, 0.0F, amount, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}};
    }
    case Kind::HueRotate: {
        const float cosine = std::cos(amount);
        const float sine = std::sin(amount);
        return {{
            0.213F + cosine * 0.787F - sine * 0.213F, 0.715F - cosine * 0.715F - sine * 0.715F, 0.072F - cosine * 0.072F + sine * 0.928F, 0.0F, 0.0F, 0.213F - cosine * 0.213F + sine * 0.143F, 0.715F + cosine * 0.285F + sine * 0.140F, 0.072F - cosine * 0.072F - sine * 0.283F, 0.0F, 0.0F, 0.213F - cosine * 0.213F - sine * 0.787F, 0.715F - cosine * 0.715F + sine * 0.715F, 0.072F + cosine * 0.928F + sine * 0.072F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F,
        }};
    }
    case Kind::ColorMatrix:
        return function.matrix;
    case Kind::Blur:
    case Kind::DropShadow:
        return {};
    }

    return {};
}

} // namespace haylen::graphics2d
