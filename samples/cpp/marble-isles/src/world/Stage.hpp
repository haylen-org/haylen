#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/nodes/World.hpp"

namespace marble {

// The world that a course is built in: what it shows and what the marble touches, with the ways that its parts load their models and shapes.
class Stage final {
  public:
    explicit Stage(haylen::core::Engine& owner);

    [[nodiscard]] haylen::core::Engine& getEngine() const noexcept {
        return engine;
    }
    [[nodiscard]] const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& getView() const noexcept {
        return view;
    }
    [[nodiscard]] haylen::physics3d::PhysicsWorld3D& getPhysics() const noexcept {
        return *physics;
    }

    [[nodiscard]] haylen::graphics3d::Model3D loadModel(std::string_view name) const;
    [[nodiscard]] haylen::graphics::Shader loadShader(std::string_view name) const;
    [[nodiscard]] std::shared_ptr<const haylen::physics3d::CollisionShape3D> makeShape(haylen::physics3d::CollisionShape3D::Geometry geometry) const;

    // The bit of a collision category that `haylen.json` names.
    [[nodiscard]] std::uint32_t getCategory(std::string_view name) const;

    // Shows many copies of a model of one mesh in one draw, each with the material of the file or with another one.
    haylen::graphics3d::MeshInstance3D addCopies(const haylen::graphics3d::Model3D& model, std::span<const haylen::math::Mat4> places, const std::optional<haylen::graphics3d::Material3D>& material = std::nullopt) const;

  private:
    haylen::core::Engine& engine;
    std::shared_ptr<haylen::nodes::World> world;
    std::shared_ptr<haylen::graphics3d::RenderWorld3D> view;
    std::shared_ptr<haylen::physics3d::PhysicsWorld3D> physics;
};

} // namespace marble
