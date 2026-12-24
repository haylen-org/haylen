#pragma once

#include <lua.hpp>

#include <cstddef>
#include <deque>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <valarray>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua {

// Moves the values of the plugin contract that are more than one plain Lua value between scripts and the C++ layer of the contract, for the providers and the clients that `haylen engine contract` generates for the Lua layer: names as texts, bytes as strings or data views, data views as the data views of Varn, objects of registered types as the userdata of their bindings or the objects of `lua::TypeObjects`, owners as the values that own things in scripts, callbacks and sinks as functions, and objects of interfaces as the userdata of their clients or as tables that implement them.
class ContractValues final {
  public:
    // Reads a struct from the table at the index and hands it to a callback or a sink, which the generated code writes for every struct that a callback or a sink carries.
    using CallbackWriter = void (*)(lua_State* L, int index, const haylen::core::ContractCallback& callback);
    using SinkWriter = void (*)(lua_State* L, int index, const HaylenSink& sink);

    // Pushes a struct that a callback or a sink receives in its C form as a table.
    using StructPusher = void (*)(lua_State* L, const void* value);

    // Keeps what the C++ layer reads from Lua values alive while it reads them: the texts and the bytes that Lua values gave, the items of lists, the data views, the objects of registered types, the sinks that functions became and the providers that tables became. A call keeps its storage until it returns, and a provider keeps the storage of its results until its next call.
    class Storage final {
      public:
        Storage() = default;
        ~Storage();

        Storage(const Storage&) = delete;
        Storage& operator=(const Storage&) = delete;

        [[nodiscard]] std::string_view keepText(std::string_view text);
        [[nodiscard]] std::span<const std::byte> keepBytes(std::span<const std::byte> bytes);
        [[nodiscard]] varn_dataview* keepView(lua_State* L, int index);

        // Keeps the Lua value at the index, such as the userdata of an object that a function returned.
        void keepValue(lua_State* L, int index);

        // Returns the items of a list, each of its empty value, which live as long as the storage.
        template <typename T> [[nodiscard]] std::span<T> makeItems(std::size_t count) {
            // A vector packs its flags into bits, which the contract cannot read as a list of `bool`.
            using Items = std::conditional_t<std::is_same_v<T, bool>, std::valarray<bool>, std::vector<T>>;
            auto items = std::make_shared<Items>(count);
            const std::span<T> made(std::begin(*items), count);
            lists.push_back(std::move(items));
            return made;
        }

        // Keeps the provider that a table became, which the storage ends with itself unless `keepUntilEnd` hands it to an owner first. A provider whose object was released ends as the storage fills up.
        void keepProvider(std::shared_ptr<ScriptedProvider> provider);

        // Keeps the provider that a table became for an object that its caller releases, which outlives the storage until then, without its table once the storage ends.
        void keepUntilRelease(std::shared_ptr<ScriptedProvider> provider);

        // Lets go of the tables of every provider, whose objects stay valid for the callers that still hold them and answer that their plugin does not run.
        void unbindProviders() noexcept;

        // Returns the provider that the table at the index already became for an interface whose objects nobody releases, or null.
        [[nodiscard]] ScriptedProvider* findProvider(lua_State* L, int index, std::string_view service) const noexcept;

        // Hands the callbacks that functions became over to the function that the call reaches next, which releases them from then on. The storage releases the ones that nothing took, such as when a later argument of the call does not read.
        void handCallbacks() noexcept;

        // Hands every provider that tables became to the owner, which ends them once it ends, so what a registration keeps lives as long as the registration.
        void keepUntilEnd(lua_State* L, HaylenOwner owner);

        // Lets go of everything it keeps, so a provider reuses its storage for its next call.
        void clear() noexcept;

      private:
        // The Lua function of a sink that a script gave, which lasts as long as the call that writes into it, and the coroutine that made the call.
        struct SinkEntry {
            lua_State* state = nullptr;
            Reference function;
            StructPusher push = nullptr;
        };

        friend class ContractValues;

        std::deque<std::string> texts;
        std::deque<std::vector<std::byte>> bytes;
        std::vector<std::shared_ptr<void>> lists;
        std::vector<Reference> values;
        std::vector<std::unique_ptr<SinkEntry>> sinks;
        std::vector<HaylenCallback> callbacks;

        // How many providers a storage holds before it first looks for finished ones.
        static constexpr std::size_t kFirstSweep = 16;

        std::vector<std::shared_ptr<ScriptedProvider>> providers;
        std::size_t sweepSize = kFirstSweep;
    };

    // Marks the userdata that a call lends to a script, an object of an interface, a sink or an object of a registered type, and makes each one unusable once the call returns, so a script that keeps it gets an error instead of reaching what the caller let go of.
    class Lent final {
      public:
        Lent() = default;
        ~Lent();

        Lent(const Lent&) = delete;
        Lent& operator=(const Lent&) = delete;

        // Lends the userdata on the top of the stack and leaves it there.
        void add(lua_State* L);

      private:
        std::vector<Reference> lent;
    };

    // Reads the field of the table with `read`, which finds its value at the top of the stack, unless the table lacks it. A value that it cannot read raises an error with the path of the field.
    template <typename Read> static void readField(lua_State* L, int table, const char* field, Read&& read) {
        if (lua_getfield(L, table, field) != LUA_TNIL) {
            ValueCheck::inField(field, read);
        }

        lua_pop(L, 1);
    }

    // Reads a field that the table must have, such as an object that its struct needs, so `read` finds `nil` for one that the table lacks and refuses it.
    template <typename Read> static void requireField(lua_State* L, int table, const char* field, Read&& read) {
        lua_getfield(L, table, field);
        ValueCheck::inField(field, read);
        lua_pop(L, 1);
    }

    // Reads the item of the list, counted from 1, as `readField` reads a field, with a `nil` item like any other value.
    template <typename Read> static void readItem(lua_State* L, int table, std::size_t item, Read&& read) {
        lua_rawgeti(L, table, static_cast<lua_Integer>(item));
        ValueCheck::inItem(item, read);
        lua_pop(L, 1);
    }

    // Pushes a code point as a string of its one character in UTF-8, or `nil` for the code point 0, which stands for none, and reads one back.
    static void pushCharacter(lua_State* L, char32_t character);
    [[nodiscard]] static char32_t readCharacter(lua_State* L, int index);

    static void pushName(lua_State* L, HaylenName name);
    [[nodiscard]] static HaylenName readName(lua_State* L, int index);

    // Pushes bytes as a Lua string, and reads a Lua string or a data view of Varn as bytes.
    static void pushBytes(lua_State* L, std::span<const std::byte> bytes);
    [[nodiscard]] static std::span<const std::byte> readBytes(lua_State* L, int index, Storage& storage);

    // Pushes a data view of Varn that shares the memory of the view, and reads one, which the storage keeps while the C++ layer reads it.
    static void pushView(lua_State* L, varn_dataview* view);
    [[nodiscard]] static varn_dataview* readView(lua_State* L, int index, Storage& storage);

    // Pushes an object of a registered type and reads one through `lua::RegisteredObjects`. The object that a script gave is valid while its value stays on the Lua stack, so a plugin that keeps it longer keeps its handle instead.
    static void pushInstance(lua_State* L, HaylenInstance instance);
    [[nodiscard]] static HaylenInstance readInstance(lua_State* L, int index);

    // Reads a value that lasts for a call, which is an object of a registered type or any value that `VariantConverter::read` takes. The storage keeps the userdata of the object, so the object lives as long as the storage.
    [[nodiscard]] static haylen::core::Variant readCallVariant(lua_State* L, int index, Storage& storage);

    // Pushes an owner of the contract as an integer, which scripts hand back to the functions that take an owner. An owner reads from such an integer, from a value that owns things in scripts, such as a scene or a table, whose end ends the owner, or from `nil`, which takes the default owner of scripts, or without one the owner that ends with the scripts.
    static void pushOwner(lua_State* L, HaylenOwner owner);
    [[nodiscard]] static HaylenOwner readOwner(lua_State* L, int index);

    // Makes a new owner of the kernel and returns the connection that ends it, which the owner of scripts at the index `owner` of the stack also ends, or nothing with an index of 0, so a function of scripts that registers through the contract hands that connection back as its own.
    [[nodiscard]] static haylen::core::Connection makeOwner(lua_State* L, int owner, HaylenOwner& made);

    // Pushes a callback that the C++ layer hands to a script as a function that takes the table of its struct, which releases the callback when the script calls `release` or lets go of it, or `nil` for a callback that nobody gave.
    static void pushCallback(lua_State* L, HaylenCallback callback, CallbackWriter write);

    // Makes a callback of a Lua function, or of a callback that the contract handed to the script, which receives the table of its struct on the frame thread and lets go of the function once the receiver releases the callback. The storage keeps the callback until it hands it over.
    [[nodiscard]] static HaylenCallback readCallback(lua_State* L, int index, StructPusher push, Storage& storage);

    // Pushes a sink as a function that takes the table of one item, which the call lends.
    static void pushSink(lua_State* L, HaylenSink sink, SinkWriter write, Lent& lent);

    // Makes a sink of a Lua function, or of a sink that the contract lent to the script, which receives the table of each item while the call writes them.
    [[nodiscard]] static HaylenSink readSink(lua_State* L, int index, StructPusher push, Storage& storage);

    // Makes the metatable of the clients of a service or an interface, named after its qualified name, whose `__index` holds the methods of the client, which `lua::ContractClients::install` does for every one as the Lua state starts.
    static void installObject(lua_State* L, const char* metatable, const luaL_Reg* methods);

    // Pushes the userdata of the client of an object of a service or an interface by the name of its metatable, and lends it when `lent` is given, or `nil` for an absent object, which has no table. An object of an interface that stays out of Lua has no methods there, and a script only hands it on.
    static void pushObject(lua_State* L, HaylenObject object, const char* metatable, Lent* lent = nullptr);

    // Returns the object of the userdata of a client at the index, or nothing for a value that is no client of the metatable. Raises an error for a client that a script released and for one that a call lent and no longer holds.
    [[nodiscard]] static bool testObject(lua_State* L, int index, const char* metatable, HaylenObject& object);
    // Returns the object that a method of its client calls, and raises an error for a value that is no client of the metatable.
    [[nodiscard]] static HaylenObject checkObject(lua_State* L, int index, const char* metatable);

    // Makes the client at the index unusable, such as the client of an object that a script released, or of the service that a wrapper of a plugin forwards to once the plugin stopped.
    static void endObject(lua_State* L, int index);

    // Ends the client of an object that a script hands over, whose receiver releases it, so a later use is an error that names the receiver, a text that lasts as long as the program. The path names the fields that lead from the table at the index to the object, or is empty for the value itself, and a value that is no client stays as it is.
    static void handOver(lua_State* L, int index, std::initializer_list<const char*> path, const char* receiver);

    // Raises the error of a value that is neither the client of an interface nor a table that implements it, and so never returns. The refusal is the sentence that says why no table implements the interface, or empty for one that tables implement.
    static int refuseObject(lua_State* L, int index, std::string_view interfaceName, std::string_view refusal = {});

    // Raises the error of a table that implements an interface without the functions that belong together, which `missing` names as `findMissing` of its provider does, and so never returns.
    static int refuseIncomplete(lua_State* L, int index, std::string_view interfaceName, std::string_view missing);

  private:
    static constexpr const char* kCallbackType = "haylen.ContractCallback";
    static constexpr const char* kSinkType = "haylen.ContractSink";

    struct ObjectData {
        HaylenObject object{};
        bool ended = false;
        // Whom the object belongs to once a script handed it over.
        const char* receiver = nullptr;
    };

    // A callback that a script releases while it runs, such as a listener that ends its own registration, lets go once its last call returned.
    struct CallbackData {
        haylen::core::ContractCallback callback;
        CallbackWriter write = nullptr;
        int calls = 0;
        bool released = false;

        void release() noexcept;
    };

    // Counts a call of a callback for as long as it runs, also when it fails.
    class CallbackCall final {
      public:
        explicit CallbackCall(CallbackData& value) noexcept;
        ~CallbackCall();

        CallbackCall(const CallbackCall&) = delete;
        CallbackCall& operator=(const CallbackCall&) = delete;

      private:
        CallbackData& data;
    };

    struct SinkData {
        HaylenSink sink{};
        SinkWriter write = nullptr;
        bool ended = false;
    };

    // Ends the lifetime of the kernel that an owner of scripts stands for when that owner ends.
    class OwnerEnding;

    // The Lua function of a callback that a script gave, which the receiver releases once.
    struct FunctionCallback {
        Reference function;
        StructPusher push = nullptr;
    };

    static HaylenResult invokeFunction(void* user, const HaylenStruct* arguments, HaylenError* error) noexcept;
    static void releaseFunction(void* user) noexcept;
    static void writeSink(void* user, const void* item) noexcept;
    static void endLent(lua_State* L, int index);

    // Checks that the value at index is a function or one of the callable objects of the metatable.
    static void requireCallable(lua_State* L, int index, const char* metatable);

    static int callCallback(lua_State* L);
    static int releaseCallback(lua_State* L);
    static int collectCallback(lua_State* L);
    static int callSink(lua_State* L);
};

} // namespace haylen::lua
