#pragma once

#include <memory>
#include <string>

#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::assets {

// An asset as scripts hold it, the `haylen.Asset` that the loads of the asset types of scripts and of plugins hand out, which keeps the asset in the cache while a Lua value holds it.
class Asset {
  public:
    Asset() = default;
    virtual ~Asset() = default;

    Asset(const Asset&) = delete;
    Asset& operator=(const Asset&) = delete;

    [[nodiscard]] virtual const std::string& getType() const noexcept = 0;
    [[nodiscard]] virtual const std::string& getPath() const noexcept = 0;

    // Pushes the value that the type made of the file, or `nil` once it is gone.
    virtual void pushValue(lua_State* L) const = 0;

    // The asset of the cache that the value stands for, which two loads of one asset share, so `==` compares them.
    [[nodiscard]] virtual const void* getIdentity() const noexcept = 0;
};

} // namespace haylen::lua::assets

namespace haylen::lua {

template <> struct Type<lua::assets::Asset> {
    static constexpr const char* kName = "haylen.Asset";
    using Storage = std::shared_ptr<lua::assets::Asset>;
};

} // namespace haylen::lua
