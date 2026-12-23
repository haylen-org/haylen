#include "haylen/lua/RegisteredObjects.hpp"

#include "haylen/lua/TypeObjects.hpp"

namespace haylen::lua {

std::optional<RegisteredObjects::Object> RegisteredObjects::find(lua_State* L, int index) {
    if (const std::optional<TypeObjects::Object> object = TypeObjects::test(L, index)) {
        // The plugin that made the object owns it, and its type tells whether it is still usable at each access.
        return Object{.type = object->type, .pointer = std::shared_ptr<void>(std::shared_ptr<void>{}, object->pointer)};
    }

    const Finder finder = kFinders.find(L, index);
    return finder != nullptr ? std::optional(finder(L, lua_absindex(L, index))) : std::nullopt;
}

} // namespace haylen::lua
