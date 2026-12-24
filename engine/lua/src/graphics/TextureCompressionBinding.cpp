#include "graphics/TextureCompressionBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics {

using haylen::graphics::Texture;
using haylen::graphics::TextureCompression;

TextureCompression TextureCompressionBinding::readOptions(lua_State* L, int index, const Texture& source) {
    TextureCompression options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    const Texture::Options inherited = TextureCompression::getSampling(source);
    const Texture::Options sampling = lua::TypeConverter::readTextureOptions(L, index, {kOptionFields, lua::Promise::kTieOptions}, inherited);
    if (sampling != inherited) {
        options.sampling = sampling;
    }

    const lua::Options fields = lua::Options::unchecked(L, index);
    fields.read("format", options.format);
    fields.read("alpha", options.alpha);
    fields.read("target", options.target);
    return options;
}

// Compresses with `compressTextureAsync(texture[, {format, alpha, target, owner, cancel}])` and the options of a texture, resolving with the compressed texture once a frame copied its last block. A device that does not compress the texture rejects with `unsupported` and the reason. The owner and the cancellation give the compression up.
int TextureCompressionBinding::compressTexture(lua_State* L) {
    const Texture texture = lua::Userdata::check<Texture>(L, 1);
    const TextureCompression options = readOptions(L, 2, texture);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics::Device& device = engine.getGraphics();
    const TextureCompression::Support support = device.getCompressionSupport(texture, options);
    const lua::Promise promise(engine);
    if (!support.format) {
        promise.reject(haylen::core::Failure{.code = "unsupported", .message = support.reason});
        promise.push(L);
        return 1;
    }

    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    device.compressTexture(texture, options, [promise](haylen::core::Result<Texture> compressed) {
        if (!compressed.isOk()) {
            promise.reject(std::move(compressed).getFailure());
            return;
        }

        promise.resolveWith([made = compressed.getValue()](lua_State* state) { lua::Stack::push(state, made); });
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 2, "graphics.compressTextureAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// Answers `{state, format}` for a texture that this device compresses and `{state, reason}` for one that it does not.
int TextureCompressionBinding::compressionSupport(lua_State* L) {
    const Texture texture = lua::Userdata::check<Texture>(L, 1);
    const TextureCompression::Support support = lua::Runtime::getEngine(L).getGraphics().getCompressionSupport(texture, readOptions(L, 2, texture));
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, support.format ? "supported" : "unsupported");
    lua_setfield(L, -2, "state");
    if (support.format) {
        lua::Stack::push(L, *support.format);
        lua_setfield(L, -2, "format");
    } else {
        lua::Stack::push(L, support.reason);
        lua_setfield(L, -2, "reason");
    }

    return 1;
}

} // namespace haylen::lua::graphics
