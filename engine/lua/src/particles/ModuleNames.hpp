#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/particles/ModuleOption.hpp"

namespace haylen::lua::particles {

// The `modules` of an emitter of either dimension in Lua: a list whose items are the names of modules, or tables with the `name` and the `options` of one.
class ModuleNames final {
  public:
    ModuleNames() = delete;

    // Reads the list on the top of the stack and finds each module through the plugin of the dimension.
    template <typename Module, typename Plugin> static void read(lua_State* L, const Plugin& plugin, std::vector<Module>& modules) {
        const int list = lua_gettop(L);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
        modules.clear();
        for (lua_Integer index = 1; index <= count; ++index) {
            lua_rawgeti(L, list, index);
            if (lua_istable(L, -1)) {
                readTable(L, plugin, modules);
            } else {
                modules.push_back(plugin.findModule(lua::Stack::read<std::string>(L, -1)));
            }

            lua_pop(L, 1);
        }
    }

    // Pushes the list, whose modules without options are their names alone.
    template <typename Module> static void push(lua_State* L, const std::vector<Module>& modules) {
        lua_createtable(L, static_cast<int>(modules.size()), 0);
        for (std::size_t index = 0; index < modules.size(); ++index) {
            const Module& module = modules[index];
            if (module.options.empty()) {
                lua::Stack::push(L, module.name);
            } else {
                lua_createtable(L, 0, 2);
                lua::Stack::push(L, module.name);
                lua_setfield(L, -2, "name");
                lua_createtable(L, 0, static_cast<int>(module.options.size()));
                for (const haylen::particles::ModuleOption& option : module.options) {
                    lua::VariantConverter::push(L, option.toVariant());
                    lua_setfield(L, -2, option.name.c_str());
                }

                lua_setfield(L, -2, "options");
            }

            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }
    }

  private:
    static constexpr std::array<std::string_view, 2> kFields{"name", "options"};

    template <typename Module, typename Plugin> static void readTable(lua_State* L, const Plugin& plugin, std::vector<Module>& modules) {
        const int table = lua_gettop(L);
        const std::optional<lua::Options> fields = lua::Options::find(L, table, {kFields});
        std::string name;
        if (fields) {
            fields->read("name", name);
        }

        if (name.empty()) {
            throw std::runtime_error("A module of an emitter is its name or a table with its \"name\" and its \"options\".");
        }

        Module module = plugin.findModule(name);
        lua_getfield(L, table, "options");
        if (!lua_isnil(L, -1)) {
            const haylen::core::Variant options = lua::VariantConverter::read(L, lua_gettop(L));
            const bool map = options.getKind() == haylen::core::Variant::Kind::Map;
            if (!map && !(options.getKind() == haylen::core::Variant::Kind::List && options.getList().empty())) {
                throw std::runtime_error(std::format("The options of the particle module \"{}\" are a table of values by their names.", name));
            }

            for (std::size_t index = 0; map && index < options.getKeys().size(); ++index) {
                module.options.push_back(haylen::particles::ModuleOption::fromVariant(options.getKeys()[index], options.getValues()[index]));
            }
        }

        lua_pop(L, 1);
        modules.push_back(std::move(module));
    }
};

} // namespace haylen::lua::particles
