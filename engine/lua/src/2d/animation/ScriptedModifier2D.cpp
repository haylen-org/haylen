#include "2d/animation/ScriptedModifier2D.hpp"

#include <utility>

#include "2d/animation/ScriptedModifierKind2D.hpp"

namespace haylen::lua::animation2d {

ScriptedModifier2D::ScriptedModifier2D(std::weak_ptr<ScriptedModifierKind2D> kind, lua_Integer table) noexcept : owner(std::move(kind)), key(table) {}

ScriptedModifier2D::~ScriptedModifier2D() {
    if (const std::shared_ptr<ScriptedModifierKind2D> kind = owner.lock()) {
        kind->getTables().forget(key);
    }
}

void ScriptedModifier2D::bind(const haylen::animation2d::Skeleton2D&) {}

void ScriptedModifier2D::apply(haylen::animation2d::ModifierPose2D& pose) {
    if (const std::shared_ptr<ScriptedModifierKind2D> kind = owner.lock()) {
        kind->apply(key, *this, pose);
    }
}

bool ScriptedModifier2D::isMoving() const {
    const std::shared_ptr<ScriptedModifierKind2D> kind = owner.lock();
    return kind && kind->getTables().isMoving(key);
}

void ScriptedModifier2D::reset() {
    if (const std::shared_ptr<ScriptedModifierKind2D> kind = owner.lock()) {
        kind->getTables().reset(key);
    }
}

} // namespace haylen::lua::animation2d
