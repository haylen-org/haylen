#pragma once

#include <memory>
#include <utility>

#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/Shape3DProvider.hpp"

namespace haylen::physics3d {

// A shape of a backend of the engine lent through `haylen.physics3d.Shape3D`, such as a shape of the built-in backend that a backend of a plugin wraps, which keeps the shape until its holder releases it.
class LentShape3D final : public Shape3DProvider {
  public:
    // Lends the shape and returns the object that its holder releases once, or an object without its table for no shape.
    [[nodiscard]] static Shape3DClient lend(std::shared_ptr<const CollisionShape3D> shape);

    // The shape that an object lends, or none for an object without its table. Throws `core::ContractError` of `HAYLEN_RESULT_INVALID` for an object that no backend of the engine made, such as a shape of another backend.
    [[nodiscard]] static std::shared_ptr<const CollisionShape3D> find(Shape3DClient shape);

    [[nodiscard]] Shape3DClient::Facts getFacts() noexcept override;
    void readTriangles(HaylenSink corners) noexcept override;
    void release() noexcept override;

  private:
    explicit LentShape3D(std::shared_ptr<const CollisionShape3D> lent) noexcept : shape(std::move(lent)) {}

    std::shared_ptr<const CollisionShape3D> shape;
};

} // namespace haylen::physics3d
