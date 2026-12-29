#include "haylen/2d/physics/WorldSettings2D.hpp"

#include <format>
#include <limits>

#include "haylen/2d/physics/PhysicsWorld2D.hpp"

namespace haylen::physics2d {

void WorldSettings2D::readSection(const core::JsonReader& section) {
    section.requireObject(kSectionKeys);
    section.readInto("gravity", gravity);
    pixelsPerMeter = readPositive(section, "pixelsPerMeter", pixelsPerMeter);
    subSteps = readWhole(section, "subSteps", subSteps, PhysicsWorld2D::kMaxSubSteps);
    threads = readWhole(section, "threads", threads, PhysicsWorld2D::kMaxThreads);
    section.readInto("continuous", continuous);
    section.readInto("sleepEnabled", sleepEnabled);
    section.readInto("interpolate", interpolate);
    if (const std::optional<core::JsonReader> spring = section.find("contactSpring")) {
        spring->requireObject(kSpringKeys);
        contactSpring.frequency = readPositive(*spring, "frequency", contactSpring.frequency);
        contactSpring.damping = readPositive(*spring, "damping", contactSpring.damping);
    }

    contactPushSpeed = readNotNegative(section, "contactPushSpeed", contactPushSpeed);
    maxLinearSpeed = readNotNegative(section, "maxLinearSpeed", maxLinearSpeed);
    restitutionThreshold = readNotNegative(section, "restitutionThreshold", restitutionThreshold);
    hitThreshold = readNotNegative(section, "hitThreshold", hitThreshold);
}

float WorldSettings2D::readPositive(const core::JsonReader& section, std::string_view key, float value) {
    const std::optional<core::JsonReader> found = section.find(key);
    if (!found) {
        return value;
    }

    const float number = found->readFloat();
    if (!(number > 0.0F)) {
        found->fail("a number above 0");
    }

    return number;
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
