#include "3d/animation/ScriptedModifier3D.hpp"

#include <utility>

#include "3d/animation/ScriptedModifierKind3D.hpp"

namespace haylen::lua::animation3d {

ScriptedModifier3D::ScriptedModifier3D(std::weak_ptr<ScriptedModifierKind3D> kind, lua_Integer table) noexcept : owner(std::move(kind)), key(table) {}

ScriptedModifier3D::~ScriptedModifier3D() {
    if (const std::shared_ptr<ScriptedModifierKind3D> kind = owner.lock()) {
        kind->getTables().forget(key);
    }
}

void ScriptedModifier3D::bind(const haylen::animation3d::Skeleton3D&) {}

void ScriptedModifier3D::apply(haylen::animation3d::ModifierPose3D& pose) {
    if (const std::shared_ptr<ScriptedModifierKind3D> kind = owner.lock()) {
        kind->apply(key, *this, pose);
    }
}

bool ScriptedModifier3D::isMoving() const {
    const std::shared_ptr<ScriptedModifierKind3D> kind = owner.lock();
    return kind && kind->getTables().isMoving(key);
}

void ScriptedModifier3D::reset() {
    if (const std::shared_ptr<ScriptedModifierKind3D> kind = owner.lock()) {
        kind->getTables().reset(key);
    }
}

} // namespace haylen::lua::animation3d
