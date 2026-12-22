#pragma once

#include <memory>
#include <utility>

#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3DClient.hpp"
#include "haylen/3d/physics/SoftBodyShape3DProvider.hpp"

namespace haylen::physics3d {

// A template of soft bodies of a backend of the engine lent through `haylen.physics3d.SoftBodyShape3D`, which keeps the template until its holder releases it.
class LentSoftBodyShape3D final : public SoftBodyShape3DProvider {
  public:
    // Lends the template and returns the object that its holder releases once.
    [[nodiscard]] static SoftBodyShape3DClient lend(std::shared_ptr<const SoftBodyShape3D> shape);

    // The template that an object lends. Throws `core::ContractError` of `HAYLEN_RESULT_INVALID` for an object that no backend of the engine made.
    [[nodiscard]] static std::shared_ptr<const SoftBodyShape3D> find(SoftBodyShape3DClient shape);

    void release() noexcept override;

  private:
    explicit LentSoftBodyShape3D(std::shared_ptr<const SoftBodyShape3D> lent) noexcept : shape(std::move(lent)) {}

    std::shared_ptr<const SoftBodyShape3D> shape;
};

} // namespace haylen::physics3d
