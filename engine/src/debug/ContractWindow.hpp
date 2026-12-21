#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/debug/Window.hpp"
#include "haylen/debug/WindowClient.hpp"

namespace haylen::debug {

// A window of the debug tools that a plugin adds through `haylen.debug.Windows`. It builds its body again from the trees that the plugin gives whenever the revision of the window changes, and hands the plugin the id of the node and the name of every event of its nodes.
class ContractWindow final : public Window {
  public:
    explicit ContractWindow(WindowClient window) noexcept : client(window) {}

    [[nodiscard]] std::string_view getTitle() const override {
        return client.getTitle();
    }
    [[nodiscard]] bool isShown() const override {
        return client.isShown();
    }

    [[nodiscard]] core::Json buildBody() override;
    void update(ui::Gui& gui, double seconds) override;
    void hear(ui::Gui& gui, const ui::NodeEvent& event) override;
    void close() override {
        client.close();
    }

  private:
    // Reads the body that the plugin gives, which must be a JSON array of node trees.
    [[nodiscard]] core::Json readBody() const;

    WindowClient client;
    std::uint64_t revision = 0;
};

} // namespace haylen::debug
