#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/debug/Window.hpp"
#include "haylen/net/NetworkConditions.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "haylen/ui/CollectionItems.hpp"

namespace haylen::net {

class NetworkToolsPlugin;

// The window `Network` of the debug tools: the simulated network, a switch between its profiles, a table with the connection to every player and the button that records the match.
class NetworkWindow final : public debug::Window {
  public:
    static constexpr std::string_view kTitle = "Network";

    explicit NetworkWindow(NetworkToolsPlugin& plugin) noexcept : tools(plugin) {}

    [[nodiscard]] std::string_view getTitle() const override {
        return kTitle;
    }
    [[nodiscard]] bool isShown() const override;
    [[nodiscard]] math::Vec2 getSize() const override {
        return {860.0F, 560.0F};
    }
    [[nodiscard]] Side getSide() const override {
        return Side::End;
    }
    [[nodiscard]] core::Json buildBody() override;
    void update(ui::Gui& gui, double seconds) override;
    void hear(ui::Gui& gui, const ui::NodeEvent& event) override;
    void close() override;

  private:
    struct Column {
        std::string_view key;
        std::string_view title;
    };

    // clang-format off
    static constexpr std::array<Column, 8> kColumns{{
        {"local", "From"}, {"player", "To"}, {"path", "Path"}, {"roundTrip", "Round trip"}, {"jitter", "Jitter"}, {"loss", "Loss"}, {"sent", "Sent"}, {"received", "Received"},
    }};
    // clang-format on
    static constexpr float kTableHeight = 280.0F;

    [[nodiscard]] static ui::CollectionItems::Item describe(const PeerWatch::Connection& connection);
    void showConditions(ui::Gui& gui);
    void showRecording(ui::Gui& gui);
    void showConnections(ui::Gui& gui);

    NetworkToolsPlugin& tools;
    std::shared_ptr<ui::CollectionItems> rows;
    std::vector<PeerWatch::Connection> connections;

    // What the window shows, which an update compares with what it would show.
    std::optional<NetworkConditions> shownConditions;
    std::optional<bool> shownRecording;
    std::vector<ui::CollectionItems::Item> shownRows;
    double elapsed = 0.0;
};

} // namespace haylen::net
