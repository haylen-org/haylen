#include "net/MessagePackExtensions.hpp"

#include <lua.hpp>

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/MessagePackWriter.hpp"

namespace haylen::lua::net {

MessagePackExtensions::Extension::Extension(lua_State* L, std::int8_t value, Functions functions) : type(value), decode(std::move(functions.decode)), encode(std::move(functions.encode)) {
    if (functions.metatable != 0) {
        metatable = lua::Reference(L, functions.metatable);
    }
}

// The functions and the metatable go at once, so an extension that ended keeps nothing of the app alive.
void MessagePackExtensions::Extension::disconnect() {
    connected = false;
    decode.reset();
    encode.reset();
    metatable.reset();
}

MessagePackExtensions::~MessagePackExtensions() {
    clear();
}

void MessagePackExtensions::clear() noexcept {
    for (const std::shared_ptr<Extension>& extension : extensions) {
        extension->disconnect();
    }

    extensions.clear();
}

// Extensions that ended leave the list whenever another joins it, and a blocked one still holds its type and its metatable.
haylen::core::Connection MessagePackExtensions::add(lua_State* L, std::int8_t type, Functions functions) {
    std::erase_if(extensions, [](const std::shared_ptr<Extension>& extension) { return !extension->isConnected(); });
    const bool decoded = std::ranges::any_of(extensions, [type](const std::shared_ptr<Extension>& extension) { return extension->decode && extension->type == type; });
    if (functions.decode && decoded) {
        throw std::invalid_argument(std::format("The MessagePack extension of type {} already has a decoder. Disconnect it before another one decodes the type.", type));
    }

    if (functions.metatable != 0 && findEncoder(L, functions.metatable) != nullptr) {
        throw std::invalid_argument("Another MessagePack extension already encodes the values of this metatable. Disconnect it before another one encodes them.");
    }

    auto extension = std::make_shared<Extension>(L, type, std::move(functions));
    extensions.push_back(extension);
    return haylen::core::Connection(extension);
}

const MessagePackExtensions::Extension* MessagePackExtensions::findDecoder(std::int8_t type) const noexcept {
    for (const std::shared_ptr<Extension>& extension : extensions) {
        if (extension->isActive() && extension->decode && extension->type == type) {
            return extension.get();
        }
    }

    return nullptr;
}

const MessagePackExtensions::Extension* MessagePackExtensions::findEncoder(lua_State* L, int metatable) const {
    const int compared = lua_absindex(L, metatable);
    for (const std::shared_ptr<Extension>& extension : extensions) {
        if (!extension->isConnected() || !extension->metatable.isValid()) {
            continue;
        }

        extension->metatable.push(L);
        const bool same = lua_rawequal(L, -1, compared) != 0;
        lua_pop(L, 1);
        if (same) {
            return extension.get();
        }
    }

    return nullptr;
}

bool MessagePackExtensions::pushDecoded(lua_State* L, std::int8_t type, std::span<const std::byte> bytes) const {
    const Extension* extension = findDecoder(type);
    if (extension == nullptr || !extension->decode->push(L)) {
        return false;
    }

    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    lua_pushinteger(L, type);
    lua_call(L, 2, 1);
    return true;
}

bool MessagePackExtensions::write(lua_State* L, int index, haylen::core::MessagePackWriter& writer) const {
    if (extensions.empty() || lua_getmetatable(L, index) == 0) {
        return false;
    }

    const Extension* extension = findEncoder(L, -1);
    lua_pop(L, 1);
    if (extension == nullptr || extension->isBlocked() || !extension->encode->push(L)) {
        return false;
    }

    const std::int8_t type = extension->type;
    lua_pushvalue(L, index);
    lua_call(L, 1, 1);
    if (lua_type(L, -1) != LUA_TSTRING) {
        lua_pop(L, 1);
        throw std::invalid_argument(std::format("The encoder of the MessagePack extension of type {} returned no string of bytes.", type));
    }

    std::size_t length = 0;
    const char* data = lua_tolstring(L, -1, &length);
    writer.writeExtension(type, std::as_bytes(std::span(data, length)));
    lua_pop(L, 1);
    return true;
}

} // namespace haylen::lua::net
