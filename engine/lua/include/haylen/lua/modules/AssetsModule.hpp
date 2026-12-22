#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/lua/Module.hpp"
#include "haylen/lua/Promise.hpp"

namespace haylen::lua::modules {

// Installs `haylen.assets`, which loads the assets of the package. The modules of plugins that add asset types also add how their assets reach Lua.
class AssetsModule final : public Module {
  public:
    template <typename T> using Pusher = std::function<void(lua_State*, const T&)>;

    // What one load reads: the file at a path of the package, or the bytes of the app that the path names, as `assets::Manager::decode` describes.
    struct Source {
        std::string path;
        std::optional<std::vector<std::uint8_t>> bytes{};
    };

    AssetsModule();

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.assets";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.lua";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;

    // Gives up the loads that Lua waits for and ends the lifetime of the module, so the asset types of Lua let go of their functions and of the values of their assets.
    void stop(haylen::core::Engine& engine) override;

    // Adds how the assets of a type, which its typed loads hand out as `T`, reach Lua. Throws `std::invalid_argument` for a type that has a form in Lua already.
    template <typename T> void addPusher(std::string type, Pusher<T> pusher) {
        addForm(std::move(type), makeForm<T>(std::move(pusher)));
    }

    // Gives the assets of an asset type of Lua their form in Lua, the `Asset` that holds the value that the function `load` of the type made. Throws `std::invalid_argument` for a type whose assets reach Lua another way.
    void addScriptedForm(const std::string& type);

    // The lifetime of the Lua values that the module and the asset types of Lua keep, which ends when the app stops, before the Lua state closes.
    [[nodiscard]] haylen::core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // Load an asset and push it, or push a promise that resolves with it. Throw `std::logic_error` when no module added how the assets of the type reach Lua.
    void load(lua_State* L, std::string_view type, Source source, const haylen::core::Json& options) const;
    // Pushes the promise of a load in the background, which the `owner` and the `cancel` of the options table at index give up with the code `cancelled`, as `Promise::tie` describes, where the function names the call.
    void loadAsync(lua_State* L, std::string_view type, Source source, const haylen::core::Json& options, int tieOptions, std::string_view function) const;

  private:
    // Rejects with the one failure shape, whose code is the name of the problem and whose data holds the path of the asset, and a cancellation that the app asked for never stops the app.
    static void reject(const Promise& promise, const haylen::assets::LoadError& error, const std::string& path);

    // How the assets of one type reach Lua, through the typed loads of the value that the type hands out.
    struct Form {
        std::function<void(lua_State*, haylen::assets::Manager&, std::string_view, Source, const haylen::core::Json&)> load;
        std::function<void(haylen::assets::Manager&, std::string_view, Source, const haylen::core::Json&, haylen::core::Lifetime, Promise)> loadAsync;
        bool scripted = false;
    };

    // The form of the assets that typed loads hand out as `T`, which the pusher puts on the stack.
    template <typename T> [[nodiscard]] Form makeForm(Pusher<T> pusher) {
        const auto push = std::make_shared<const Pusher<T>>(std::move(pusher));

        // clang-format off
        return {
            .load = [push](lua_State* L, haylen::assets::Manager& assets, std::string_view name, Source source, const haylen::core::Json& options) {
                if (source.bytes) {
                    (*push)(L, assets.decode<T>(name, source.path, std::move(*source.bytes), options));
                    return;
                }

                (*push)(L, assets.load<T>(name, source.path, options));
            },
            .loadAsync = [this, push](haylen::assets::Manager& assets, std::string_view name, Source source, const haylen::core::Json& options, haylen::core::Lifetime cancellation, Promise promise) {
                const std::uint64_t id = ++lastLoad;
                haylen::assets::Manager::AsyncOptions async{.options = options, .cancellation = std::move(cancellation)};
                const haylen::assets::Handle<T> handle = source.bytes ? assets.decodeAsync<T>(name, source.path, std::move(*source.bytes), std::move(async)) : assets.loadAsync<T>(name, source.path, std::move(async));
                loading.insert_or_assign(id, std::make_shared<const haylen::assets::Handle<T>>(handle));
                handle.onDone([this, id, push, promise, loaded = source.path](const haylen::assets::Handle<T>& done) {
                    loading.erase(id);
                    if (const haylen::assets::LoadError* error = done.getError()) {
                        reject(promise, *error, loaded);
                        return;
                    }

                    promise.resolveWith([push, asset = done.get()](lua_State* state) { (*push)(state, asset); });
                }, lifetime.getLifetime());
            },
        };
        // clang-format on
    }

    void addForm(std::string type, Form form);

    // The form of a type, the form that a module added for its name, or the form of every type that a plugin adds through the contract, whose assets reach Lua as an `Asset` whose value is the object that the plugin made.
    [[nodiscard]] const Form& getForm(const haylen::assets::Manager& assets, std::string_view type) const;

    std::unordered_map<std::string, Form> forms;
    Form pluginForm;

    // The handles of the loads that Lua waits for, which keep each load going until it ends.
    std::unordered_map<std::uint64_t, std::shared_ptr<const void>> loading;
    std::uint64_t lastLoad = 0;
    haylen::core::LifetimeSource lifetime;
};

} // namespace haylen::lua::modules
