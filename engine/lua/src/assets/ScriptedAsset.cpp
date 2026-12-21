#include "assets/ScriptedAsset.hpp"

#include <lua.hpp>

#include <utility>

#include "assets/ScriptedType.hpp"

namespace haylen::lua::assets {

ScriptedAsset::ScriptedAsset(std::shared_ptr<const ScriptedType> assetType, std::string assetPath, Reference made) : type(std::move(assetType)), path(std::move(assetPath)), reference(std::move(made)) {}

const std::string& ScriptedAsset::getType() const noexcept {
    return type->getName();
}

void ScriptedAsset::pushValue(lua_State* L) const {
    if (!reference.isValid()) {
        lua_pushnil(L);
        return;
    }

    reference.push(L);
}

void ScriptedAsset::setValue(Reference value) {
    reference = std::move(value);
}

void ScriptedAsset::release() noexcept {
    reference.reset();
}

} // namespace haylen::lua::assets
