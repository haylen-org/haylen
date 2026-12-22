#include "development/ScriptedReloadHandler.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua::development {

// The function runs as a protected call, so its error rejects the file with the stack of the script, and an answer that names no change rejects it too.
ScriptedReloadHandler::Result ScriptedReloadHandler::reload(haylen::core::Engine&, const std::string& path) {
    using Change = haylen::platform::HotReloadPlugin::Change;
    const StackScope scope(state);
    if (!function->push(state)) {
        throw std::runtime_error(std::format("The handler of hot reload that took \"{}\" ended with its owner.", path));
    }

    Stack::push(state, path);
    Runtime::protectedCall(state, 1, 2);
    const char* changeName = lua_type(state, -2) == LUA_TSTRING ? lua_tostring(state, -2) : "";
    const std::optional<Change> change = haylen::core::EnumNames<Change>::fromName(changeName);
    if (!change || (*change != Change::InPlace && *change != Change::NextLoad && *change != Change::Restart)) {
        throw std::runtime_error(std::format("The handler of hot reload answered no change for \"{}\". Return \"inPlace\", \"nextLoad\" or \"restart\" and the sentence that tells why.", path));
    }

    const int reasonType = lua_type(state, -1);
    if (reasonType != LUA_TSTRING && reasonType != LUA_TNIL) {
        throw std::runtime_error(std::format("The handler of hot reload answered a reason for \"{}\" that is no text. Return the sentence that tells why as a string.", path));
    }

    Result result{.change = *change};
    if (reasonType == LUA_TSTRING) {
        result.reason = lua_tostring(state, -1);
    }

    return result;
}

} // namespace haylen::lua::development
