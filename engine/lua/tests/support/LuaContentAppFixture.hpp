#pragma once

#include <lua.hpp>

#include <map>
#include <memory>
#include <string>
#include <utility>

#include "content/BytecodeCompiler.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "support/ContentAppFixture.hpp"
#include "support/LuaApplication.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::test {

// An app that runs a protected release whose modules are Lua bytecode, for the tests that drive the content from Lua. Its `source/main.lua` sets the global `started`.
class LuaContentAppFixture : public ContentAppFixture {
  protected:
    LuaContentAppFixture() : ContentAppFixture(std::make_shared<lua::content::BytecodeCompiler>()) {}

    [[nodiscard]] bool hasStarted() const override {
        lua_State* L = engine->getService<lua::ScriptPlugin>().getState();
        lua_getglobal(L, "started");
        const bool started = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        return started;
    }

    [[nodiscard]] std::unique_ptr<EngineFixture> play(EngineFixture::Options options) override {
        std::unique_ptr<core::Application> application = configurePlugins ? std::make_unique<LuaApplication>(configurePlugins) : nullptr;
        return std::make_unique<LuaFixture>(std::map<std::string, std::string>{}, std::move(application), std::move(options));
    }
};

} // namespace haylen::test
