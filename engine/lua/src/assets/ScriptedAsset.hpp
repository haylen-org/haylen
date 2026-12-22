#pragma once

#include <memory>
#include <string>

#include "assets/Asset.hpp"
#include "haylen/lua/Reference.hpp"

struct lua_State;

namespace haylen::lua::assets {

class ScriptedType;

// The asset of an asset type of Lua, which holds the value that the function `load` of its type made and that `reload` replaces. Lua reaches it as a `haylen.Asset`, and the cache keeps it while a Lua value or a preload group holds it. Only Lua and the asset manager hold it, so it goes on the frame thread.
class ScriptedAsset final : public Asset {
  public:
    ScriptedAsset(std::shared_ptr<const ScriptedType> assetType, std::string assetPath, Reference made);

    [[nodiscard]] const std::string& getType() const noexcept override;
    [[nodiscard]] const std::string& getPath() const noexcept override {
        return path;
    }

    // Pushes the value, or `nil` once the scripts stopped.
    void pushValue(lua_State* L) const override;
    [[nodiscard]] const void* getIdentity() const noexcept override {
        return this;
    }

    void setValue(Reference value);

    // Lets go of the value before the Lua state closes.
    void release() noexcept;

  private:
    std::shared_ptr<const ScriptedType> type;
    std::string path;
    Reference reference;
};

} // namespace haylen::lua::assets
