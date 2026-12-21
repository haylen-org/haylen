#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::assets {

class ScriptedAsset;

// An asset type that a Lua table describes: its `name`, the `extensions` that load as it and the `options` it takes, the function `load(bytes, path, options)`, which returns the value of an asset made from the bytes of its file, and the optional function `reload(value, bytes, path, options)`, which returns the value of an asset whose file changed. The manager reads the file on the I/O pool and the functions run on the frame thread. The type lets go of its functions and of the values of its assets once the scripts end, before the Lua state closes.
class ScriptedType final : public std::enable_shared_from_this<ScriptedType> {
  public:
    using Description = haylen::assets::Manager::Type<std::shared_ptr<ScriptedAsset>, std::vector<std::uint8_t>, ScriptedAsset>;

    static constexpr std::array<std::string_view, 5> kFields{"name", "extensions", "options", "load", "reload"};

    // Reads the table at the index, whose functions belong to the owner at its index, or to no owner with an index of 0. Throws `std::invalid_argument` for a table without a name or the function `load`.
    ScriptedType(lua_State* L, int typeIndex, int ownerIndex, haylen::core::Lifetime scripts);

    ScriptedType(const ScriptedType&) = delete;
    ScriptedType& operator=(const ScriptedType&) = delete;

    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }

    // The type as the asset manager adds it, whose loads keep it alive.
    [[nodiscard]] Description describe();

  private:
    [[nodiscard]] std::shared_ptr<ScriptedAsset> create(const std::vector<std::uint8_t>& bytes, const haylen::assets::Manager::Request& request);
    void update(ScriptedAsset& asset, const haylen::assets::Manager::Request& request);

    // Reads a list of names of the table at the index, which may leave it out.
    [[nodiscard]] std::vector<std::string> readNames(lua_State* L, int table, const char* field) const;

    // Throw once the scripts ended, or once the owner of the functions ended.
    void requireFunction(const std::unique_ptr<lua::Owners::Function>& function, std::string_view functionName, const std::string& path) const;
    void pushFunction(lua_State* L, const lua::Owners::Function& function, std::string_view functionName, const std::string& path) const;

    // Pushes the bytes, the path and the options of the request after the values on the stack, calls the function below them and returns the reference of the value it returns, which must not be `nil`.
    [[nodiscard]] Reference call(lua_State* L, int arguments, const std::vector<std::uint8_t>& bytes, const haylen::assets::Manager::Request& request, std::string_view functionName) const;
    void release() noexcept;

    lua_State* main;
    std::string name;
    std::vector<std::string> extensions;
    std::vector<std::string> options;
    std::unique_ptr<lua::Owners::Function> loadFunction;
    std::unique_ptr<lua::Owners::Function> reloadFunction;

    // The assets that the type made, whose values it lets go of with its functions.
    std::vector<std::weak_ptr<ScriptedAsset>> assets;
    haylen::core::ScopedConnection ending;
};

} // namespace haylen::lua::assets
