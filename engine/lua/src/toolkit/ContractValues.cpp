#include "haylen/lua/ContractValues.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "runtime/Owners.hpp"
#include "varn/dataview/DataView.h"
#include "varn/dataview/DataViewModule.h"

namespace haylen::lua {

// Ends an owner of the plugin contract with the owner of the scripts that holds the link, and marks it as one that retires with that one.
class ContractValues::OwnerEnding final : public Owners::RetiringLink {
  public:
    OwnerEnding(haylen::core::LifetimesClient client, HaylenOwner target) noexcept : lifetimes(client), owner(target) {}

    void disconnect() override {
        lifetimes.end(std::exchange(owner, 0));
    }
    [[nodiscard]] bool isConnected() const noexcept override {
        return owner != 0;
    }
    void setBlocked(bool) override {}
    [[nodiscard]] bool isBlocked() const noexcept override {
        return false;
    }
    void setRetiring(bool value) override {
        if (value) {
            lifetimes.retire(owner);
        } else {
            lifetimes.cancelRetirement(owner);
        }
    }

  private:
    haylen::core::LifetimesClient lifetimes;
    HaylenOwner owner;
};

ContractValues::Storage::~Storage() {
    clear();
}

std::string_view ContractValues::Storage::keepText(std::string_view text) {
    return texts.emplace_back(text);
}

std::span<const std::byte> ContractValues::Storage::keepBytes(std::span<const std::byte> value) {
    return bytes.emplace_back(value.begin(), value.end());
}

varn_dataview* ContractValues::Storage::keepView(lua_State* L, int index) {
    const varn::dataview::DataView& view = varn::dataview::DataViewModule::check(L, index);
    keepValue(L, index);
    return view.handle();
}

void ContractValues::Storage::keepValue(lua_State* L, int index) {
    values.emplace_back(L, index);
}

void ContractValues::Storage::keepProvider(std::shared_ptr<ScriptedProvider> provider) {
    // The bound grows with what is still in use, so the look at every provider costs little for each one that joins.
    if (providers.size() >= sweepSize) {
        std::erase_if(providers, [](const std::shared_ptr<ScriptedProvider>& kept) { return kept->isFinished(); });
        sweepSize = std::max(kFirstSweep, providers.size() * 2);
    }

    providers.push_back(std::move(provider));
}

void ContractValues::Storage::keepUntilRelease(std::shared_ptr<ScriptedProvider> provider) {
    ScriptedProvider::holdUntilRelease(provider);
    keepProvider(std::move(provider));
}

void ContractValues::Storage::handCallbacks() noexcept {
    callbacks.clear();
}

void ContractValues::Storage::unbindProviders() noexcept {
    for (const std::shared_ptr<ScriptedProvider>& provider : providers) {
        provider->unbindTable();
    }
}

ScriptedProvider* ContractValues::Storage::findProvider(lua_State* L, int index, std::string_view service) const noexcept {
    const void* table = lua_topointer(L, index);
    const auto found = std::ranges::find_if(providers, [&](const std::shared_ptr<ScriptedProvider>& kept) { return kept->gives(service, table); });
    return found != providers.end() ? found->get() : nullptr;
}

// The end action holds the providers, so the kernel lets go of them when the owner ends, at the latest with the owner of the scripts, before their Lua state closes.
void ContractValues::Storage::keepUntilEnd(lua_State* L, HaylenOwner owner) {
    if (providers.empty()) {
        return;
    }

    if (owner == 0) {
        throw std::invalid_argument("A table that implements an interface of the plugin contract lives as long as its registration, which needs an owner. Name an owner, such as a scene or the plugin.");
    }

    auto kept = std::make_shared<Storage>();
    kept->providers = std::exchange(providers, {});
    const haylen::core::LifetimesClient lifetimes = Runtime::getEngine(L).getService<ScriptPlugin>().getLifetimes();

    // clang-format off
    const HaylenCallback ending = haylen::core::ContractCallback::make<haylen::core::LifetimesClient::Ended>([kept](const haylen::core::LifetimesClient::Ended&) {
        kept->clear();
    });
    // clang-format on
    lifetimes.addEndAction(owner, ending);
}

void ContractValues::Storage::clear() noexcept {
    texts.clear();
    bytes.clear();
    lists.clear();
    values.clear();
    sinks.clear();
    for (const HaylenCallback& callback : std::exchange(callbacks, {})) {
        haylen::core::ContractCallback(callback).release();
    }

    unbindProviders();
    providers.clear();
}

ContractValues::Lent::~Lent() {
    for (const Reference& value : lent) {
        lua_State* L = value.getState();
        value.push(L);
        endLent(L, -1);
        lua_pop(L, 1);
    }
}

void ContractValues::Lent::add(lua_State* L) {
    lent.emplace_back(L, -1);
}

void ContractValues::pushCharacter(lua_State* L, char32_t character) {
    if (character == U'\0') {
        lua_pushnil(L);
        return;
    }

    std::string text;
    haylen::core::Utf8::append(text, character);
    Stack::push(L, text);
}

char32_t ContractValues::readCharacter(lua_State* L, int index) {
    if (lua_isnil(L, index)) {
        return U'\0';
    }

    const std::string_view text = Stack::read<std::string_view>(L, index);
    if (!haylen::core::Utf8::isValid(text) || haylen::core::Utf8::countCodePoints(text) != 1) {
        throw std::runtime_error(std::format("The text \"{}\" is not one character. Give a string of one character, or nil for none.", text));
    }

    std::size_t offset = 0;
    return haylen::core::Utf8::decode(text, offset);
}

void ContractValues::pushName(lua_State* L, HaylenName name) {
    Stack::push(L, haylen::core::Names::getText(name));
}

HaylenName ContractValues::readName(lua_State* L, int index) {
    return haylen::core::Names::intern(Stack::read<std::string_view>(L, index));
}

void ContractValues::pushBytes(lua_State* L, std::span<const std::byte> bytes) {
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

// A string is copied, since Lua may collect it once the call returns, and a data view shares its memory while the storage keeps it.
std::span<const std::byte> ContractValues::readBytes(lua_State* L, int index, Storage& storage) {
    if (lua_type(L, index) == LUA_TSTRING) {
        std::size_t size = 0;
        const char* text = lua_tolstring(L, index, &size);
        return storage.keepBytes(std::span(reinterpret_cast<const std::byte*>(text), size));
    }

    if (varn::dataview::DataViewModule::test(L, index) == nullptr) {
        ValueCheck::failType(L, index, "string or dataview");
    }

    varn_dataview* view = storage.keepView(L, index);
    const varn::dataview::DataView shared = varn::dataview::DataView::share(view);
    return std::span<const std::byte>(shared.data(), shared.size());
}

void ContractValues::pushView(lua_State* L, varn_dataview* view) {
    varn::dataview::DataViewModule::push(L, varn::dataview::DataView::share(view));
}

varn_dataview* ContractValues::readView(lua_State* L, int index, Storage& storage) {
    return storage.keepView(L, index);
}

void ContractValues::pushInstance(lua_State* L, HaylenInstance instance) {
    RegisteredObjects::push(L, instance);
}

HaylenInstance ContractValues::readInstance(lua_State* L, int index) {
    const std::optional<HaylenInstance> instance = RegisteredObjects::read(L, index);
    if (!instance) {
        ValueCheck::failType(L, index, "object of a registered type");
    }

    return *instance;
}

haylen::core::Variant ContractValues::readCallVariant(lua_State* L, int index, Storage& storage) {
    const haylen::core::Variant value = VariantConverter::readCallValue(L, index);
    if (value.getKind() == haylen::core::Variant::Kind::Object) {
        storage.keepValue(L, index);
    }

    return value;
}

void ContractValues::pushOwner(lua_State* L, HaylenOwner owner) {
    Stack::push(L, owner);
}

// The owner of the contract that a value of scripts names is a new lifetime of the kernel, which ends when that value ends.
HaylenOwner ContractValues::readOwner(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TNUMBER) {
        return Stack::read<HaylenOwner>(L, index);
    }

    const int absolute = lua_absindex(L, index);
    int owner = absolute;
    if (lua_isnil(L, absolute)) {
        owner = Owners::pushDefault(L);
        if (owner == 0) {
            return Runtime::getEngine(L).getService<ScriptPlugin>().getScripts();
        }
    } else {
        Owners::checkOwner(L, absolute);
    }

    HaylenOwner made = 0;
    static_cast<void>(makeOwner(L, owner, made));
    if (owner != absolute) {
        lua_pop(L, 1);
    }

    return made;
}

haylen::core::Connection ContractValues::makeOwner(lua_State* L, int owner, HaylenOwner& made) {
    const ScriptPlugin& plugin = Runtime::getEngine(L).getService<ScriptPlugin>();
    const haylen::core::LifetimesClient lifetimes = plugin.getLifetimes();
    made = lifetimes.create({.parent = plugin.getScripts()});

    auto ending = std::make_shared<OwnerEnding>(lifetimes, made);
    const haylen::core::Connection connection(ending);
    if (owner != 0) {
        Owners::add(L, owner, std::move(ending));
        return connection;
    }

    // Without an owner of scripts, the kernel keeps the link until the owner ends, so the connection still ends it.
    // clang-format off
    const HaylenCallback keeping = haylen::core::ContractCallback::make<haylen::core::LifetimesClient::Ended>([ending](const haylen::core::LifetimesClient::Ended&) {});
    // clang-format on
    static_cast<void>(lifetimes.addEndAction(made, keeping));
    return connection;
}

void ContractValues::pushCallback(lua_State* L, HaylenCallback callback, CallbackWriter write) {
    if (callback.invoke == nullptr) {
        haylen::core::ContractCallback(callback).release();
        lua_pushnil(L);
        return;
    }

    auto* data = static_cast<CallbackData*>(lua_newuserdatauv(L, sizeof(CallbackData), 0));
    new (data) CallbackData{.callback = haylen::core::ContractCallback(callback), .write = write};
    if (Userdata::newMetatable(L, kCallbackType)) {
        lua_pushcfunction(L, &Binding::native<&callCallback>);
        lua_setfield(L, -2, "__call");
        lua_pushcfunction(L, &collectCallback);
        lua_setfield(L, -2, "__gc");
        lua_createtable(L, 0, 1);
        lua_pushcfunction(L, &Binding::native<&releaseCallback>);
        lua_setfield(L, -2, "release");
        lua_setfield(L, -2, "__index");
    }

    lua_setmetatable(L, -2);
}

void ContractValues::CallbackData::release() noexcept {
    released = true;
    if (calls == 0) {
        callback.release();
    }
}

ContractValues::CallbackCall::CallbackCall(CallbackData& value) noexcept : data(value) {
    ++data.calls;
}

ContractValues::CallbackCall::~CallbackCall() {
    --data.calls;
    if (data.released) {
        data.release();
    }
}

int ContractValues::callCallback(lua_State* L) {
    auto* data = static_cast<CallbackData*>(luaL_checkudata(L, 1, kCallbackType));
    if (data->released) {
        throw std::runtime_error("The callback was released. Call a callback only until you release it.");
    }

    luaL_checktype(L, 2, LUA_TTABLE);
    const CallbackCall call(*data);
    data->write(L, 2, data->callback);
    return 0;
}

int ContractValues::releaseCallback(lua_State* L) {
    auto* data = static_cast<CallbackData*>(luaL_checkudata(L, 1, kCallbackType));
    data->release();
    return 0;
}

// Lua collects on the frame thread, where the contract releases callbacks.
int ContractValues::collectCallback(lua_State* L) {
    auto* data = static_cast<CallbackData*>(lua_touserdata(L, 1));
    data->~CallbackData();
    return 0;
}

void ContractValues::requireCallable(lua_State* L, int index, const char* metatable) {
    if (luaL_testudata(L, index, metatable) == nullptr) {
        ValueCheck::requireType(L, index, LUA_TFUNCTION);
    }
}

HaylenCallback ContractValues::readCallback(lua_State* L, int index, StructPusher push, Storage& storage) {
    requireCallable(L, index, kCallbackType);
    auto entry = std::make_unique<FunctionCallback>(FunctionCallback{.function = Reference(L, index), .push = push});
    HaylenCallback& kept = storage.callbacks.emplace_back();
    kept = {.invoke = &invokeFunction, .user = entry.release(), .release = &releaseFunction};
    return kept;
}

// A failure of the function reaches the code that invoked the callback, with its Lua stack inside the engine.
HaylenResult ContractValues::invokeFunction(void* user, const HaylenStruct* arguments, HaylenError* error) noexcept {
    const auto* entry = static_cast<const FunctionCallback*>(user);
    // clang-format off
    return haylen::core::ContractCallback::run(error, [entry, arguments] {
        Runtime::protectedRun(entry->function.getState(), [entry, arguments](lua_State* running) {
            entry->function.push(running);
            entry->push(running, arguments);
            lua_call(running, 1, 0);
        });
    });
    // clang-format on
}

void ContractValues::releaseFunction(void* user) noexcept {
    const std::unique_ptr<FunctionCallback> released(static_cast<FunctionCallback*>(user));
}

void ContractValues::pushSink(lua_State* L, HaylenSink sink, SinkWriter write, Lent& lent) {
    auto* data = static_cast<SinkData*>(lua_newuserdatauv(L, sizeof(SinkData), 0));
    *data = SinkData{.sink = sink, .write = write, .ended = false};
    if (Userdata::newMetatable(L, kSinkType)) {
        lua_pushcfunction(L, &Binding::native<&callSink>);
        lua_setfield(L, -2, "__call");
    }

    lua_setmetatable(L, -2);
    lent.add(L);
}

int ContractValues::callSink(lua_State* L) {
    auto* data = static_cast<SinkData*>(luaL_checkudata(L, 1, kSinkType));
    if (data->ended) {
        throw std::runtime_error("The sink belongs to a call that returned. Write into a sink only while its call runs.");
    }

    luaL_checktype(L, 2, LUA_TTABLE);
    data->write(L, 2, data->sink);
    return 0;
}

HaylenSink ContractValues::readSink(lua_State* L, int index, StructPusher push, Storage& storage) {
    requireCallable(L, index, kSinkType);
    auto entry = std::make_unique<Storage::SinkEntry>(Storage::SinkEntry{.state = L, .function = Reference(L, index), .push = push});
    const HaylenSink sink{.write = &writeSink, .user = entry.get()};
    storage.sinks.push_back(std::move(entry));
    return sink;
}

void ContractValues::writeSink(void* user, const void* item) noexcept {
    const auto* entry = static_cast<const Storage::SinkEntry*>(user);
    try {
        // clang-format off
        Runtime::protectedRun(entry->state, [entry, item](lua_State* running) {
            entry->function.push(running);
            entry->push(running, item);
            lua_call(running, 1, 0);
        });
        // clang-format on
    } catch (const std::exception& failure) {
        Runtime::reportError(entry->state, failure);
    }
}

void ContractValues::installObject(lua_State* L, const char* metatable, const luaL_Reg* methods) {
    if (Userdata::newMetatable(L, metatable)) {
        lua_pushstring(L, metatable);
        lua_setfield(L, -2, "__name");
        lua_newtable(L);
        luaL_setfuncs(L, methods, 0);
        lua_setfield(L, -2, "__index");
    }

    lua_pop(L, 1);
}

void ContractValues::pushObject(lua_State* L, HaylenObject object, const char* metatable, Lent* lent) {
    if (object.table == nullptr) {
        lua_pushnil(L);
        return;
    }

    auto* data = static_cast<ObjectData*>(lua_newuserdatauv(L, sizeof(ObjectData), 0));
    *data = ObjectData{.object = object};
    // Lua holds no client of an interface that stays out of it, so the first object of one that reaches a script makes its metatable without methods, through which the script hands the object on as it is.
    Userdata::newMetatable(L, metatable);
    lua_setmetatable(L, -2);
    if (lent != nullptr) {
        lent->add(L);
    }
}

bool ContractValues::testObject(lua_State* L, int index, const char* metatable, HaylenObject& object) {
    auto* data = static_cast<ObjectData*>(luaL_testudata(L, index, metatable));
    if (data == nullptr) {
        return false;
    }

    if (data->receiver != nullptr) {
        throw std::runtime_error(std::format("The object \"{}\" now belongs to {}. Use an object before you hand it over, and make another one or ask for it again to go on.", metatable, data->receiver));
    }

    if (data->ended) {
        throw std::runtime_error(std::format("The object \"{}\" was released, or it belongs to a call that returned or to a plugin that stopped. Use an object only while what handed it over holds it.", metatable));
    }

    object = data->object;
    return true;
}

HaylenObject ContractValues::checkObject(lua_State* L, int index, const char* metatable) {
    HaylenObject object{};
    if (!testObject(L, index, metatable, object)) {
        ValueCheck::failType(L, index, metatable);
    }

    return object;
}

void ContractValues::endObject(lua_State* L, int index) {
    endLent(L, index);
}

void ContractValues::handOver(lua_State* L, int index, std::initializer_list<const char*> path, const char* receiver) {
    const int top = lua_gettop(L);
    lua_pushvalue(L, index);
    for (const char* field : path) {
        if (lua_istable(L, -1)) {
            lua_getfield(L, -1, field);
        }
    }

    if (lua_type(L, -1) == LUA_TUSERDATA) {
        static_cast<ObjectData*>(lua_touserdata(L, -1))->receiver = receiver;
    }

    lua_settop(L, top);
}

int ContractValues::refuseIncomplete(lua_State* L, int index, std::string_view interfaceName, std::string_view missing) {
    return ValueCheck::fail(L, index, std::format("The table of an object \"{}\" needs {}. Add what it lacks to the table.", interfaceName, missing));
}

int ContractValues::refuseObject(lua_State* L, int index, std::string_view interfaceName, std::string_view refusal) {
    if (!refusal.empty() && lua_istable(L, index)) {
        return ValueCheck::fail(L, index, refusal);
    }

    return ValueCheck::failType(L, index, std::format("object \"{}\" {}", interfaceName, refusal.empty() ? "or table that implements it" : "that the engine handed over"));
}

void ContractValues::endLent(lua_State* L, int index) {
    if (lua_getmetatable(L, index) == 0) {
        return;
    }

    luaL_getmetatable(L, kSinkType);
    const bool sink = lua_rawequal(L, -1, -2) != 0;
    lua_pop(L, 2);
    if (sink) {
        static_cast<SinkData*>(lua_touserdata(L, index))->ended = true;
        return;
    }

    static_cast<ObjectData*>(lua_touserdata(L, index))->ended = true;
}

} // namespace haylen::lua
