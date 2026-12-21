#include "haylen/2d/physics/WorldSettings2D.hpp"

#include <format>
#include <limits>

#include "haylen/2d/physics/World2D.hpp"

namespace haylen::physics2d {

void WorldSettings2D::readSection(const core::JsonReader& section) {
    section.requireObject(kSectionKeys);
    section.readInto("gravity", gravity);
    if (const std::optional<core::JsonReader> scale = section.find("pixelsPerMeter")) {
        pixelsPerMeter = scale->readFloat();
        if (!(pixelsPerMeter > 0.0F)) {
            scale->fail("a number above 0");
        }
    }

    subSteps = readWhole(section, "subSteps", subSteps, World2D::kMaxSubSteps);
    threads = readWhole(section, "threads", threads, World2D::kMaxThreads);
    section.readInto("continuous", continuous);
    section.readInto("sleepEnabled", sleepEnabled);
    section.readInto("interpolate", interpolate);
    contactHertz = readNotNegative(section, "contactHertz", contactHertz);
    contactDampingRatio = readNotNegative(section, "contactDampingRatio", contactDampingRatio);
    contactPushSpeed = readNotNegative(section, "contactPushSpeed", contactPushSpeed);
    maxLinearSpeed = readNotNegative(section, "maxLinearSpeed", maxLinearSpeed);
    restitutionThreshold = readNotNegative(section, "restitutionThreshold", restitutionThreshold);
    hitThreshold = readNotNegative(section, "hitThreshold", hitThreshold);
}

float WorldSettings2D::readNotNegative(const core::JsonReader& section, std::string_view key, float value) {
    const std::optional<core::JsonReader> found = section.find(key);
    return found ? found->readFloat(0.0F, std::numeric_limits<float>::max()) : value;
}

std::optional<float> WorldSettings2D::readNotNegative(const core::JsonReader& section, std::string_view key, std::optional<float> value) {
    const std::optional<core::JsonReader> found = section.find(key);
    return found ? std::optional<float>{found->readFloat(0.0F, std::numeric_limits<float>::max())} : value;
}

int WorldSettings2D::readWhole(const core::JsonReader& section, std::string_view key, int value, int highest) {
    const std::optional<core::JsonReader> found = section.find(key);
    if (!found) {
        return value;
    }

    const int number = found->readWhole<int>();
    if (number < 1 || number > highest) {
        found->fail(std::format("a whole number from 1 to {}", highest));
    }

    return number;
}

} // namespace haylen::physics2d
