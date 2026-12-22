#pragma once

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

class Session;

// A ray that the runtime of a session casts into the world around the person in every frame, such as from the middle of the screen of a phone where the app shows where a model lands, and the places where it meets the world, nearest first. A runtime of augmented reality finds them on the planes, the points, the meshes and the depth that it tracks. The hit test ends when the app removes it, when its owner ends or when its session ends.
class HitTest final {
  public:
    using Options = SessionClient::HitTest;
    using Kind = SessionClient::HitKind;

    // A place where the ray meets the world in the space of the session: the point, whose y axis is the normal of the surface there, its distance in meters along the ray, what the ray met and the number of the plane of `Session::getPlanes` that it met, 0 for none.
    struct Hit {
        SessionClient::Pose pose{};
        float distance = 0.0F;
        Kind kind = Kind::Plane;
        std::uint64_t plane = 0;
    };

    ~HitTest() = default;

    HitTest(const HitTest&) = delete;
    HitTest& operator=(const HitTest&) = delete;

    // The ray and what it meets.
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Where the ray meets the world in the frame that the app updates, nearest first, empty before the runtime published the first hits and where the ray meets nothing.
    [[nodiscard]] std::span<const Hit> getHits() const noexcept {
        return hits;
    }

    [[nodiscard]] bool isRemoved() const noexcept {
        return session == nullptr;
    }

    // Stops the hit test, whose hits stay empty from then on. Removing it again changes nothing.
    void remove() noexcept;

  private:
    friend class Session;

    HitTest(Session& parent, std::uint64_t number, const Options& ray, core::Lifetime holder) : session(&parent), key(number), options(ray), owner(std::move(holder)) {}

    Session* session;
    std::uint64_t key;
    Options options;
    core::Lifetime owner;
    std::vector<Hit> hits;
};

} // namespace haylen::xr
