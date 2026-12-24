#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/SoftBody/SoftBodySharedSettings.h>

#include <cstdint>
#include <string_view>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"

namespace haylen::physics3d::jolt {

// The shared settings of Jolt behind a template of soft bodies, which never change once made, so worlds on any thread share them.
class SoftBodyShape3D final : public physics3d::SoftBodyShape3D {
  public:
    // Builds the shared settings from settings that `SoftBodyShape3D::Settings::validate` checked.
    explicit SoftBodyShape3D(const Settings& settings);

    // Returns the template of Jolt behind a template that this backend made, which `SoftBody3D::Options::validate` checks before.
    [[nodiscard]] static const SoftBodyShape3D& of(const physics3d::SoftBodyShape3D& value);

    [[nodiscard]] std::string_view getBackendName() const noexcept override {
        return Backend3D::kName;
    }

    [[nodiscard]] const JPH::SoftBodySharedSettings& getSharedSettings() const noexcept {
        return *shared;
    }

    // The inverse of the mass of a vertex that is not pinned, its share of the mass of the template.
    [[nodiscard]] float getVertexInverseMass() const noexcept {
        return inverseMass;
    }

  private:
    // The tolerance of the angle between two faces of a quad that shear across it, as Jolt measures it.
    static constexpr float kQuadTolerance = 0.14F;

    // Two paths to pins whose lengths differ by no more than this share of their length, about the rounding of their sums, lead to the pins alike.
    static constexpr float kTetherTie = 1.0e-4F;

    [[nodiscard]] static float computeInverseMass(const Settings& settings);
    [[nodiscard]] static JPH::Ref<JPH::SoftBodySharedSettings> build(const Settings& settings, float inverseMass);

    // Adds the edges of the settings that the faces did not give, each once.
    static void addEdges(JPH::SoftBodySharedSettings& shared, const Settings& settings);

    // Adds a tether from each vertex that is not pinned to each pinned vertex closest along the edges.
    static void addTethers(JPH::SoftBodySharedSettings& shared, const Settings& settings);
    static bool joinSources(std::vector<std::uint32_t>& into, const std::vector<std::uint32_t>& from);

    static void addSkin(JPH::SoftBodySharedSettings& shared, const Settings& settings);

    float inverseMass = 0.0F;
    JPH::Ref<JPH::SoftBodySharedSettings> shared;
};

} // namespace haylen::physics3d::jolt
