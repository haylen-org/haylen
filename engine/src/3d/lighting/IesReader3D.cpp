#include "3d/lighting/IesReader3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <system_error>

#include <fast_float/fast_float.h>

#include "haylen/math/Math.hpp"

namespace haylen::lighting3d {

// The photometry of the file becomes the grid: every direction of the grid takes the intensity that the photometry gives it, blended between its four nearest angles, and the grid keeps the shares of the brightest of them.
IesReader3D::Profile IesReader3D::read(std::string_view source, std::string_view name, const Limits& limits) {
    IesReader3D reader(source, name);
    const Photometry photometry = reader.read(limits.maxAngles, limits.maxValues);
    if (photometry.type == Type::C && photometry.horizontal.size() > 1 && !getFold(photometry.horizontal)) {
        reader.fail(std::format("gives horizontal angles from {} to {} degrees, while LM-63 takes 0, 0 to 90, 0 to 180, 90 to 270 or 0 to 360", photometry.horizontal.front(), photometry.horizontal.back()));
    }

    Profile profile;
    profile.samples.resize(limits.verticalSamples * limits.horizontalSamples);
    for (std::size_t row = 0; row < limits.verticalSamples; ++row) {
        const float vertical = math::Math::kPi * static_cast<float>(row) / static_cast<float>(limits.verticalSamples - 1);
        for (std::size_t column = 0; column < limits.horizontalSamples; ++column) {
            const float horizontal = 2.0F * math::Math::kPi * static_cast<float>(column) / static_cast<float>(limits.horizontalSamples);
            profile.samples[(row * limits.horizontalSamples) + column] = getIntensity(photometry, vertical, horizontal);
        }
    }

    profile.peakIntensity = *std::ranges::max_element(profile.samples);
    if (profile.peakIntensity <= 0.0F) {
        reader.fail("sends no light along any direction");
    }

    for (float& sample : profile.samples) {
        sample /= profile.peakIntensity;
    }

    return profile;
}

IesReader3D::IesReader3D(std::string_view source, std::string_view name) noexcept : text(source), file(name) {}

// After the keywords come the count of lamps, their lumens, the candela multiplier, the counts of the angles, the photometry, the units and the size of the luminaire, then the ballast factor, the ballast lamp factor and the watts, the angles and the candela values. LM-63-2019 gives the type of the generation of the file where the earlier versions give the ballast lamp factor, which then scales no candela value.
IesReader3D::Photometry IesReader3D::read(std::size_t maxAngles, std::size_t maxValues) {
    skipKeywords();
    static_cast<void>(readNumber("count of lamps"));
    static_cast<void>(readNumber("lumens of each lamp"));
    const float multiplier = readNumber("candela multiplier");
    const std::size_t verticalCount = readCount("count of vertical angles", maxAngles);
    const std::size_t horizontalCount = readCount("count of horizontal angles", maxAngles);
    const float type = readNumber("type of photometry");
    for (std::string_view what : {"type of units", "width of the luminaire", "length of the luminaire", "height of the luminaire"}) {
        static_cast<void>(readNumber(what));
    }

    const float ballast = readNumber("ballast factor");
    const float lamp = readNumber(generationType ? "type of the generation of the file" : "ballast lamp factor");
    static_cast<void>(readNumber("input watts"));
    if (verticalCount * horizontalCount > maxValues) {
        fail("holds " + std::to_string(verticalCount * horizontalCount) + " candela values, more than the " + std::to_string(maxValues) + " that Haylen reads");
    }

    if (type == 3.0F) {
        fail("gives the photometry of type A, which Haylen does not read, so export it with the photometry of type C");
    }

    if (type != 1.0F && type != 2.0F) {
        fail("names no type of photometry of LM-63");
    }

    const float scale = multiplier * ballast * (generationType ? 1.0F : lamp);
    if (!std::isfinite(scale) || scale < 0.0F) {
        fail("gives a candela multiplier or a ballast factor that is not a finite number of 0 or more");
    }

    Photometry photometry;
    photometry.type = type == 1.0F ? Type::C : Type::B;
    const float limit = photometry.type == Type::C ? 180.0F : 90.0F;
    photometry.vertical = readAngles(verticalCount, photometry.type == Type::C ? 0.0F : -90.0F, limit, "vertical angles");
    photometry.horizontal = readAngles(horizontalCount, photometry.type == Type::C ? 0.0F : -90.0F, photometry.type == Type::C ? 360.0F : 90.0F, "horizontal angles");
    photometry.intensities.resize(verticalCount * horizontalCount);
    for (float& intensity : photometry.intensities) {
        const float candela = readNumber("candela values");
        if (!std::isfinite(candela) || candela < 0.0F) {
            fail("gives a candela value that is not a finite number of 0 or more");
        }

        intensity = candela * scale;
    }

    return photometry;
}

// The keywords end at the line that starts with `TILT=`, after the first line, which names LM-63-2019 as `IES:LM-63-2019`, and a tilt that the file includes brings the geometry of its lamp, the count of its angles, its angles and its factors before the photometry.
void IesReader3D::skipKeywords() {
    while (position < text.size()) {
        const std::size_t end = std::min(text.find('\n', position), text.size());
        std::string_view line = text.substr(position, end - position);
        position = std::min(end + 1, text.size());
        const std::size_t start = line.find_first_not_of(" \t\r");
        line = start == std::string_view::npos ? std::string_view{} : line.substr(start);
        if (line.starts_with("IES:LM-63-2019")) {
            generationType = true;
        }

        if (!line.starts_with("TILT=")) {
            continue;
        }

        if (line.substr(5).starts_with("INCLUDE")) {
            static_cast<void>(readNumber("geometry of the tilt"));
            const std::size_t count = readCount("count of the angles of the tilt", kMaxTiltAngles);
            for (std::size_t index = 0; index < 2 * count; ++index) {
                static_cast<void>(readNumber("angles and factors of the tilt"));
            }
        }

        return;
    }

    fail("has no line \"TILT=\", which every IES file of LM-63 holds before its photometry");
}

float IesReader3D::readNumber(std::string_view what) {
    const std::size_t start = text.find_first_not_of(" \t\r\n,", position);
    if (start == std::string_view::npos) {
        fail("ends before its " + std::string(what));
    }

    float value = 0.0F;
    const auto [end, error] = fast_float::from_chars(text.data() + start, text.data() + text.size(), value);
    if (error != std::errc{} || !std::isfinite(value)) {
        fail("gives no number for its " + std::string(what));
    }

    position = static_cast<std::size_t>(end - text.data());
    return value;
}

std::size_t IesReader3D::readCount(std::string_view what, std::size_t max) {
    const float value = readNumber(what);
    if (value < 1.0F || value > static_cast<float>(max) || value != std::floor(value)) {
        fail("gives a " + std::string(what) + " that is not a whole number from 1 to " + std::to_string(max));
    }

    return static_cast<std::size_t>(value);
}

std::vector<float> IesReader3D::readAngles(std::size_t count, float low, float high, std::string_view what) {
    std::vector<float> angles(count);
    for (std::size_t index = 0; index < count; ++index) {
        angles[index] = readNumber(what);
        if (angles[index] < low || angles[index] > high || (index > 0 && angles[index] <= angles[index - 1])) {
            fail(std::format("gives {} that do not grow from {} to {} degrees", what, low, high));
        }
    }

    return angles;
}

void IesReader3D::fail(const std::string& reason) const {
    throw std::invalid_argument("The IES file \"" + std::string(file) + "\" " + reason + ".");
}

// The intensity along a direction of the grid in candela. Type C measures the vertical angle from the direction of the light and the horizontal angle around it, folded into the range of the file by its symmetry. Type B turns its horizontal angle around the axis of the width of the light from the direction of the light, and measures its vertical angle from the plane across that axis, so only the half of the sphere in front of the light lies in its range.
float IesReader3D::getIntensity(const Photometry& photometry, float vertical, float horizontal) noexcept {
    const float toDegrees = 180.0F / math::Math::kPi;
    if (photometry.type == Type::C) {
        const float degrees = horizontal * toDegrees;
        const float folded = photometry.horizontal.size() == 1 ? photometry.horizontal.front() : getFold(photometry.horizontal)->apply(degrees);
        return interpolate(photometry, vertical * toDegrees, folded);
    }

    // The direction in the frame of the light: x along the width axis, y across it, and z along the direction of the light.
    const float x = std::sin(vertical) * std::cos(horizontal);
    const float y = std::sin(vertical) * std::sin(horizontal);
    const float z = std::cos(vertical);
    float around = std::atan2(x, z) * toDegrees;
    float elevation = std::asin(std::clamp(y, -1.0F, 1.0F)) * toDegrees;
    if (std::abs(around) > 90.0F) {
        return 0.0F;
    }
    if (photometry.horizontal.front() >= 0.0F) {
        around = std::abs(around);
    }

    if (photometry.vertical.front() >= 0.0F) {
        elevation = std::abs(elevation);
    }

    return interpolate(photometry, elevation, around);
}

// A fold of the horizontal angles of type C into the range of the file: a quarter of the turn mirrored at 90 and 180 degrees, a half mirrored at 180 degrees, the half from 90 to 270 degrees mirrored at both ends, or the whole turn.
std::optional<IesReader3D::Fold> IesReader3D::getFold(const std::vector<float>& angles) noexcept {
    const float first = angles.front();
    const float last = angles.back();
    if (first == 0.0F && (last == 90.0F || last == 180.0F || last == 360.0F)) {
        return Fold{.first = first, .last = last};
    }

    if (first == 90.0F && last == 270.0F) {
        return Fold{.first = first, .last = last};
    }

    return std::nullopt;
}

float IesReader3D::Fold::apply(float degrees) const noexcept {
    float angle = degrees - (360.0F * std::floor(degrees / 360.0F));
    if (first == 90.0F) {
        return angle < 90.0F ? 180.0F - angle : (angle > 270.0F ? 540.0F - angle : angle);
    }

    if (last <= 180.0F && angle > 180.0F) {
        angle = 360.0F - angle;
    }

    if (last == 90.0F && angle > 90.0F) {
        angle = 180.0F - angle;
    }

    return angle;
}

// The candela of a pair of angles of the file, blended between the nearest angles on both sides, or 0 for a vertical angle outside the angles of the file, whose light it does not measure, and the nearest horizontal angle outside them.
float IesReader3D::interpolate(const Photometry& photometry, float vertical, float horizontal) noexcept {
    const std::vector<float>& verticals = photometry.vertical;
    if (vertical < verticals.front() || vertical > verticals.back()) {
        return 0.0F;
    }

    const Between down = getBetween(verticals, vertical);
    const Between across = getBetween(photometry.horizontal, horizontal);
    const std::size_t stride = verticals.size();
    const std::vector<float>& values = photometry.intensities;
    const float near = std::lerp(values[(across.low * stride) + down.low], values[(across.low * stride) + down.high], down.share);
    const float far = std::lerp(values[(across.high * stride) + down.low], values[(across.high * stride) + down.high], down.share);
    return std::lerp(near, far, across.share);
}

IesReader3D::Between IesReader3D::getBetween(const std::vector<float>& angles, float angle) noexcept {
    if (angles.size() == 1 || angle <= angles.front()) {
        return {};
    }

    if (angle >= angles.back()) {
        return {.low = angles.size() - 1, .high = angles.size() - 1};
    }

    const auto above = std::ranges::upper_bound(angles, angle);
    const auto high = static_cast<std::size_t>(above - angles.begin());
    const std::size_t low = high - 1;
    return {.low = low, .high = high, .share = (angle - angles[low]) / (angles[high] - angles[low])};
}

} // namespace haylen::lighting3d
