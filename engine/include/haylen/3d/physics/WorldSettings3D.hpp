#pragma once

#include <array>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The settings of a 3D physics world, in meters, seconds and kilograms. The `physics3d` section of `haylen.json` gives the defaults of every world of the app, and each world may change them when it is made.
// A step advances the world by the time it receives in `collisionSteps` equal parts. Each part solves velocities `velocitySteps` times and positions `positionSteps` times. A body sleeps once every point of it moves slower than `sleepVelocity` for `timeBeforeSleep` seconds. Contacts start within `speculativeContactDistance` of each other, the solver leaves `penetrationSlop` of overlap to keep piles steady, a body bounces only when it hits faster than `restitutionThreshold`, and two bodies whose events take hits report one when they meet faster than `hitThreshold`.
// The limits stay for the life of the world: the bodies it holds, the pairs of bodies whose bounds touch, the contacts it solves in one step, the threads that step it. The memory that a step works in follows the limits, and grows when the joints and soft bodies of the world need more. A world that interpolates keeps the transforms of the last two steps of every body that moves, from its start on, so it draws them smoothly between fixed steps. Bodies take the enhanced removal of internal edges of the world unless they set their own, which smooths the slide of a body over the edges inside a mesh.
struct WorldSettings3D {
    math::Vec3 gravity{0.0F, -math::Math::kStandardGravity, 0.0F};
    int collisionSteps = 1;
    int velocitySteps = 10;
    int positionSteps = 2;
    bool sleepEnabled = true;
    float timeBeforeSleep = 0.5F;
    float sleepVelocity = 0.03F;
    float speculativeContactDistance = 0.02F;
    float penetrationSlop = 0.02F;
    float restitutionThreshold = 1.0F;
    float hitThreshold = 1.0F;
    int maxBodies = 10240;
    int maxBodyPairs = 65536;
    int maxContactConstraints = 20480;
    int threads = 1;
    bool interpolate = false;
    bool enhancedInternalEdgeRemoval = false;

    // The most of each limit, far beyond what a device holds, which keeps every count within what the backends index.
    static constexpr int kMaxSteps = 64;
    static constexpr int kMaxThreads = 64;
    static constexpr int kMaxCount = (1 << 23) - 1;

    // The keys of the settings, as `haylen.json` and the options of a world name them.
    static constexpr std::array<std::string_view, 17> kKeys{"gravity", "collisionSteps", "velocitySteps", "positionSteps", "sleepEnabled", "timeBeforeSleep", "sleepVelocity", "speculativeContactDistance", "penetrationSlop", "restitutionThreshold", "hitThreshold", "maxBodies", "maxBodyPairs", "maxContactConstraints", "threads", "interpolate", "enhancedInternalEdgeRemoval"};

    // The key of the backend in the `physics3d` section of `haylen.json`, which the plugin `haylen.physics3d` reads and the settings leave to it.
    static constexpr std::string_view kBackendKey = "backend";

    // Reads the `physics3d` section of `haylen.json` over these settings and checks them, leaving its `categories` to `CollisionCategories3D` and its `backend` to the plugin. Throws `std::invalid_argument` with a sentence that names the key as `haylen.json` writes it, such as `physics3d.velocitySteps`.
    void readSection(const core::Json& section);

    // Throws `std::invalid_argument` for a value out of its range, with a sentence that names the setting with the prefix and the place, such as `physics3d.` and ` in "haylen.json"`, or neither.
    void validate(std::string_view prefix = {}, std::string_view place = {}) const;

  private:
    template <typename T> static void readValue(const core::Json& section, std::string_view key, T& target);
    static void readGravity(const core::Json& section, math::Vec3& target);
    static void requireRange(std::string_view prefix, std::string_view place, std::string_view key, double value, double lowest, double highest);
};

} // namespace haylen::physics3d
