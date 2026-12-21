#pragma once

#include <memory>
#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::core {
class LogSinks;
}

namespace haylen::lua::modules {

// Installs `haylen.log`, which writes lines to the log of the engine, and holds the sinks that scripts add to the log until the app stops.
class LogModule final : public Module {
  public:
    LogModule();
    ~LogModule() override;

    LogModule(const LogModule&) = delete;
    LogModule& operator=(const LogModule&) = delete;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.log";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.lua";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
    void stop(haylen::core::Engine& engine) override;

    [[nodiscard]] core::LogSinks& getSinks() noexcept;

  private:
    std::unique_ptr<core::LogSinks> sinks;
};

} // namespace haylen::lua::modules
