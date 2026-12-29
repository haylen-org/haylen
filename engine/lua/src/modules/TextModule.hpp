#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.text`, with laid out text, rich text and the functions that measure text with the options of a 2D draw.
class TextModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.text";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.text";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;

  private:
    static int open(lua_State* L);
};

} // namespace haylen::lua::modules
