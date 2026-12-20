#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/lua/Module.hpp"
#include "haylen/lua/Promise.hpp"

namespace haylen::lua::modules {

// Installs `haylen.assets`, which loads the assets of the package. The modules of plugins that add asset types also add how their assets reach Lua.
class AssetsModule final : public Module {
  public:
    template <typename T> using Pusher = std::function<void(lua_State*, const T&)>;

    AssetsModule();

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.assets";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.lua";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;

    // Adds how the assets of a type, which its typed loads hand out as `T`, reach Lua. Throws `std::invalid_argument` for a type that has a form in Lua already.
    template <typename T> void addPusher(std::string type, Pusher<T> pusher) {
        const auto push = std::make_shared<const Pusher<T>>(std::move(pusher));

        // clang-format off
        addForm(std::move(type), {
            .load = [push](lua_State* L, haylen::assets::Manager& assets, std::string_view name, std::string_view path, const haylen::core::Json& options) {
                (*push)(L, assets.load<T>(name, path, options));
            },
            .loadAsync = [push](haylen::assets::Manager& assets, std::string_view name, std::string_view path, const haylen::core::Json& options, Promise promise) {
                assets.loadAsync<T>(name, path, [push, promise](T asset, std::string error) {
                    if (!error.empty()) {
                        promise.reject(std::move(error));
                        return;
                    }

                    promise.resolveWith([push, asset = std::move(asset)](lua_State* state) { (*push)(state, asset); });
                }, options);
            },
        });
        // clang-format on
    }

    // Load an asset and push it, or push a promise that resolves with it. Throw `std::logic_error` when no module added how the assets of the type reach Lua.
    void load(lua_State* L, std::string_view type, std::string_view path, const haylen::core::Json& options) const;
    void loadAsync(lua_State* L, std::string_view type, std::string_view path, const haylen::core::Json& options) const;

  private:
    // How the assets of one type reach Lua, through the typed loads of the value that the type hands out.
    struct Form {
        std::function<void(lua_State*, haylen::assets::Manager&, std::string_view, std::string_view, const haylen::core::Json&)> load;
        std::function<void(haylen::assets::Manager&, std::string_view, std::string_view, const haylen::core::Json&, Promise)> loadAsync;
    };

    void addForm(std::string type, Form form);
    [[nodiscard]] const Form& getForm(std::string_view type) const;

    std::unordered_map<std::string, Form> forms;
};

} // namespace haylen::lua::modules
