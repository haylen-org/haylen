#pragma once

#include <memory>
#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::net {
class MessagePackExtensions;
}

namespace haylen::lua::modules {

// Installs `haylen.net`, with the connections of the multiplayer layer, and holds the extensions of MessagePack that scripts add until the app stops.
class NetModule final : public Module {
  public:
    NetModule();
    ~NetModule() override;

    NetModule(const NetModule&) = delete;
    NetModule& operator=(const NetModule&) = delete;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.net";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.net";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
    void stop(haylen::core::Engine& engine) override;

    [[nodiscard]] net::MessagePackExtensions& getMessagePackExtensions() noexcept;

  private:
    std::unique_ptr<net::MessagePackExtensions> messagePackExtensions;
};

} // namespace haylen::lua::modules
