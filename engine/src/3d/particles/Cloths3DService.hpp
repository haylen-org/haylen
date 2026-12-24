#pragma once

#include <memory>
#include <string_view>

#include "3d/particles/SimulationsService3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/particles/Cloth3D.hpp"
#include "haylen/3d/particles/Cloths3DClient.hpp"
#include "haylen/3d/particles/Cloths3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The types of the cloths of plugins.
struct ClothTypes3D {
    using Provider = Cloths3DProvider;
    using Simulation = Cloth3D;
    using ContractObstacle = HaylenParticles3DCloths3DObstacle;

    static constexpr std::string_view kName = "cloth";

    [[nodiscard]] static Cloth3D::Obstacle toObstacle(const ContractObstacle& given) noexcept;
};

// The provider of `haylen.particles3d.Cloths3D`, which makes cloths of the meshes of plugins.
class Cloths3DService final : public SimulationsService3D<ClothTypes3D> {
  public:
    using SimulationsService3D::SimulationsService3D;

    [[nodiscard]] Cloths3DClient::Options getDefaults() noexcept override;
    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Cloths3DClient::Options& options) override;
    [[nodiscard]] Cloths3DClient::Description describe(HaylenHandle cloth) override;
    void setPose(HaylenHandle cloth, math::Vec3 position, math::Quat rotation) override;
    void releasePins(HaylenHandle cloth) override;
    void restart(HaylenHandle cloth) override;
    void setWind(HaylenHandle cloth, math::Vec3 wind) override;
    void setGusts(HaylenHandle cloth, float gusts) override;

  private:
    [[nodiscard]] static Cloth3D::Options toOptions(const Cloths3DClient::Options& given);

    // Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a mesh that keeps no vertices.
    [[nodiscard]] std::shared_ptr<const graphics3d::Mesh3D::KeptData> readMesh(HaylenHandle mesh) const;
};

} // namespace haylen::particles3d
