#pragma once

#include <memory>
#include <string>

#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::assets {

class ScriptedType;

// The asset of an asset type of Lua, which holds the value that the function `load` of its type made and that `reload` replaces. Lua reaches it as a `haylen.Asset`, and the cache keeps it while a Lua value or a preload group holds it. Only Lua and the asset manager hold it, so it goes on the frame thread.
class ScriptedAsset final {
  public:
    ScriptedAsset(std::shared_ptr<const ScriptedType> assetType, std::string assetPath, Reference made);

    ScriptedAsset(const ScriptedAsset&) = delete;
    ScriptedAsset& operator=(const ScriptedAsset&) = delete;

    [[nodiscard]] const std::string& getType() const noexcept;
    [[nodiscard]] const std::string& getPath() const noexcept {
        return path;
    }

    // Pushes the value, or `nil` once the scripts stopped.
    void pushValue(lua_State* L) const;
    void setValue(Reference value);

    // Lets go of the value before the Lua state closes.
    void release() noexcept;

  private:
    std::shared_ptr<const ScriptedType> type;
    std::string path;
    Reference reference;
};

} // namespace haylen::lua::assets

namespace haylen::lua {

template <> struct Type<lua::assets::ScriptedAsset> {
    static constexpr const char* kName = "haylen.Asset";
    using Storage = std::shared_ptr<lua::assets::ScriptedAsset>;
};

} // namespace haylen::lua
