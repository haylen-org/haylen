#include "net/MessagePackBinding.hpp"

#include <array>
#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/MessagePack.hpp"
#include "haylen/core/MessagePackTimestamp.hpp"
#include "haylen/core/MessagePackWriter.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "net/Failures.hpp"
#include "net/MessagePackExtensions.hpp"

namespace haylen::lua::net {

MessagePackCodec::DecodeOptions MessagePackBinding::readDecodeOptions(const std::optional<lua::Options>& fields) {
    MessagePackCodec::DecodeOptions options;
    if (fields) {
        fields->read("largeIntegers", options.largeIntegers);
    }

    return options;
}

MessagePackCodec::Codec MessagePackBinding::checkCodec(lua_State* L, int index) {
    const int codec = lua_absindex(L, index);
    return {.extensions = &lua::Userdata::check<MessagePackExtensions>(L, codec), .index = codec};
}

// A `haylen.Bytes` value becomes a binary value, a `haylen.MessagePackTimestamp` the timestamp of MessagePack, and a value of a metatable that an extension of the codec encodes becomes that extension.
int MessagePackBinding::encode(lua_State* L, const MessagePackCodec::Codec& codec, int value) {
    luaL_checkany(L, value);
    haylen::core::MessagePackWriter writer;
    MessagePackCodec::write(L, value, codec, writer);
    const std::span<const std::byte> encoded = writer.getBytes();
    lua_pushlstring(L, reinterpret_cast<const char*>(encoded.data()), encoded.size());
    return 1;
}

int MessagePackBinding::decode(lua_State* L, const MessagePackCodec::Codec& codec, int bytes) {
    const std::string_view text = lua::Stack::read<std::string_view>(L, bytes);
    const std::optional<lua::Options> fields = lua::Options::find(L, bytes + 1, {kDecodeOptions});
    const MessagePackCodec::DecodeOptions options = readDecodeOptions(fields);
    const std::span<const std::byte> message = std::as_bytes(std::span(text.data(), text.size()));
    haylen::core::MessagePack::validate(message);
    MessagePackCodec::push(L, message, codec, options);
    return 1;
}

// The bytes are copied once and checked on the task pool, and the values are made once on the frame thread, where the decoders of the extensions run, so every coroutine that awaits the promise receives the same value. The promise holds the codec until then.
int MessagePackBinding::decodeAsync(lua_State* L, int codec, int bytes) {
    const std::string_view text = lua::Stack::read<std::string_view>(L, bytes);
    const std::optional<lua::Options> fields = lua::Options::find(L, bytes + 1, {kDecodeOptions, lua::Promise::kTieOptions});
    lua::Cancellation::check(L, bytes + 1);
    const MessagePackCodec::DecodeOptions options = readDecodeOptions(fields);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua_State* main = lua::Runtime::getMainThread(L);
    const lua::Promise promise(engine);
    auto copy = std::make_shared<std::vector<std::byte>>(text.size());
    std::memcpy(copy->data(), text.data(), text.size());
    auto held = std::make_shared<lua::Reference>();
    if (codec != 0) {
        *held = lua::Reference(L, codec);
    }

    // clang-format off
    engine.getJobs().run([copy] {
        haylen::core::MessagePack::validate(*copy);
        return true;
    }, [main, promise, copy, held, options](haylen::core::Result<bool> result) {
        if (!result.isOk()) {
            haylen::core::Failure failure = std::move(result).getFailure();
            if (failure.code == haylen::core::Failure::kFailed) {
                failure.code = "invalid";
            }

            promise.reject(std::move(failure));
            return;
        }

        if (promise.isSettled()) {
            return;
        }

        auto value = std::make_shared<lua::Reference>();
        try {
            lua::Runtime::protectedRun(main, [&copy, &held, &options, &value](lua_State* state) {
                const int top = lua_gettop(state);
                MessagePackCodec::Codec decoding;
                if (held->isValid()) {
                    held->push(state);
                    decoding = checkCodec(state, -1);
                }

                MessagePackCodec::push(state, *copy, decoding, options);
                *value = lua::Reference(state, -1);
                lua_settop(state, top);
            });
        } catch (const std::exception& exception) {
            promise.reject(haylen::core::Failure{.code = "invalid", .message = haylen::core::ExceptionText::describe(exception)});
            return;
        }

        promise.resolveWith([value](lua_State* state) { value->push(state); });
    });
    // clang-format on
    promise.tie(L, bytes + 1, codec == 0 ? "net.decodeMessagePackAsync" : "codec:decodeAsync");
    promise.push(L);
    return 1;
}

int MessagePackBinding::encodeMessagePack(lua_State* L) {
    return encode(L, {}, 1);
}

int MessagePackBinding::decodeMessagePack(lua_State* L) {
    return decode(L, {}, 1);
}

int MessagePackBinding::decodeMessagePackAsync(lua_State* L) {
    return decodeAsync(L, 0, 1);
}

// Makes a codec with `newMessagePack({extensions = {{type = 7, decode = fn, encode = fn, metatable = mt}, ...}})`, whose extensions belong to it alone.
int MessagePackBinding::newMessagePack(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kCodecOptions});
    lua::Userdata::emplace<MessagePackExtensions>(L);
    const int codec = lua_gettop(L);
    if (!fields || !fields->push("extensions")) {
        lua_newtable(L);
    } else if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The \"extensions\" of a MessagePack codec are a list of tables, one for each extension.");
    }

    lua::Userdata::check<MessagePackExtensions>(L, codec).read(L, codec, -1);
    lua_pop(L, 1);
    return 1;
}

// Makes a timestamp with `messagePackTimestamp(seconds, nanoseconds)`, the seconds since the start of 1970 in UTC and the nanoseconds within the second, which default to 0.
int MessagePackBinding::messagePackTimestamp(lua_State* L) {
    const auto seconds = lua::Stack::read<std::int64_t>(L, 1);
    const lua_Integer nanoseconds = luaL_optinteger(L, 2, 0);
    haylen::core::MessagePackTimestamp::checkNanoseconds(nanoseconds);
    lua::Userdata::emplace<haylen::core::MessagePackTimestamp>(L, seconds, static_cast<std::uint32_t>(nanoseconds));
    return 1;
}

int MessagePackBinding::codecEncode(lua_State* L) {
    return encode(L, checkCodec(L, 1), 2);
}

int MessagePackBinding::codecDecode(lua_State* L) {
    return decode(L, checkCodec(L, 1), 2);
}

int MessagePackBinding::codecDecodeAsync(lua_State* L) {
    std::ignore = checkCodec(L, 1);
    return decodeAsync(L, 1, 2);
}

int MessagePackBinding::getSeconds(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::core::MessagePackTimestamp>(L, 1).getSeconds());
    return 1;
}

int MessagePackBinding::getNanoseconds(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::core::MessagePackTimestamp>(L, 1).getNanoseconds());
    return 1;
}

int MessagePackBinding::timestampEqual(lua_State* L) {
    const auto* first = lua::Userdata::test<haylen::core::MessagePackTimestamp>(L, 1);
    const auto* second = lua::Userdata::test<haylen::core::MessagePackTimestamp>(L, 2);
    lua_pushboolean(L, first != nullptr && second != nullptr && *first == *second ? 1 : 0);
    return 1;
}

int MessagePackBinding::timestampLess(lua_State* L) {
    const bool less = lua::Userdata::check<haylen::core::MessagePackTimestamp>(L, 1) < lua::Userdata::check<haylen::core::MessagePackTimestamp>(L, 2);
    lua_pushboolean(L, less ? 1 : 0);
    return 1;
}

int MessagePackBinding::timestampLessOrEqual(lua_State* L) {
    const bool lessOrEqual = lua::Userdata::check<haylen::core::MessagePackTimestamp>(L, 1) <= lua::Userdata::check<haylen::core::MessagePackTimestamp>(L, 2);
    lua_pushboolean(L, lessOrEqual ? 1 : 0);
    return 1;
}

int MessagePackBinding::timestampToString(lua_State* L) {
    const haylen::core::MessagePackTimestamp& timestamp = lua::Userdata::check<haylen::core::MessagePackTimestamp>(L, 1);
    const std::string text = std::format("MessagePackTimestamp({}, {})", timestamp.getSeconds(), timestamp.getNanoseconds());
    lua::Stack::push(L, std::string_view(text));
    return 1;
}

void MessagePackBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"encodeMessagePack", &lua::Binding::native<&Failures::coded<&encodeMessagePack>>},
        {"decodeMessagePack", &lua::Binding::native<&Failures::coded<&decodeMessagePack>>},
        {"decodeMessagePackAsync", &lua::Binding::native<&Failures::coded<&decodeMessagePackAsync>>},
        {"newMessagePack", &lua::Binding::native<&Failures::coded<&newMessagePack>>},
        {"messagePackTimestamp", &lua::Binding::native<&Failures::coded<&messagePackTimestamp>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void MessagePackBinding::install(lua_State* L) {
    lua::ClassBuilder<MessagePackExtensions>(L).function("encode", &lua::Binding::native<&Failures::coded<&codecEncode>>).function("decode", &lua::Binding::native<&Failures::coded<&codecDecode>>).function("decodeAsync", &lua::Binding::native<&Failures::coded<&codecDecodeAsync>>).install();
    lua::ClassBuilder<haylen::core::MessagePackTimestamp>(L).property("seconds", &lua::Binding::native<&Failures::coded<&getSeconds>>).property("nanoseconds", &lua::Binding::native<&Failures::coded<&getNanoseconds>>).meta("__eq", &lua::Binding::native<&timestampEqual>).meta("__lt", &lua::Binding::native<&timestampLess>).meta("__le", &lua::Binding::native<&timestampLessOrEqual>).meta("__tostring", &lua::Binding::native<&timestampToString>).install();
}

} // namespace haylen::lua::net
