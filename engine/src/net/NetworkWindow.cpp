#include "net/NetworkWindow.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "net/NetworkToolsPlugin.hpp"
#include "ui/components/buttons/Button.hpp"
#include "ui/components/choices/SegmentedControl.hpp"

namespace haylen::net {

bool NetworkWindow::isShown() const {
    return tools.isWindowVisible();
}

void NetworkWindow::close() {
    tools.setWindowVisible(false);
}

core::Json NetworkWindow::buildBody() {
    rows.reset();
    shownConditions.reset();
    shownRecording.reset();
    shownRows.clear();
    elapsed = PeerWatch::kMeasureInterval;

    core::Json columns = core::Json::array();
    for (const Column& column : kColumns) {
        columns.push_back({{"key", column.key}, {"text", column.title}});
    }

    // clang-format off
    const core::Json profiles = core::Json::array({{{"id", "none"}, {"text", "None"}}, {{"id", "wifi"}, {"text", "Wi-Fi"}}, {{"id", "mobile"}, {"text", "Mobile"}}, {{"id", "poor"}, {"text", "Poor"}}});
    return core::Json::array({
        {{"kind", "haylen.label"}, {"text", "Simulated network"}},
        {{"kind", "haylen.segmentedControl"}, {"id", "profile"}, {"items", profiles}, {"selected", "none"}},
        {{"kind", "haylen.label"}, {"id", "conditions"}, {"text", ""}, {"color", "textMuted"}},
        {{"kind", "haylen.dataGrid"}, {"id", "connections"}, {"height", kTableHeight}, {"columns", std::move(columns)}},
        {{"kind", "haylen.button"}, {"id", "record"}, {"text", "Record the match"}},
        {{"kind", "haylen.label"}, {"id", "failure"}, {"text", ""}, {"color", "dangerText"}, {"visible", false}},
    });
    // clang-format on
}

// The table changes as often as the connections are measured, so a person reads its figures.
void NetworkWindow::update(ui::Gui& gui, double seconds) {
    if (!rows) {
        rows = std::make_shared<ui::CollectionItems>();
        gui.getCollection("connections").setSource(rows);
    }

    showConditions(gui);
    showRecording(gui);
    elapsed += seconds;
    if (elapsed >= PeerWatch::kMeasureInterval) {
        elapsed = 0.0;
        showConnections(gui);
    }
}

void NetworkWindow::showConditions(ui::Gui& gui) {
    const NetworkConditions& conditions = tools.getWatch().getConditions();
    if (shownConditions == conditions) {
        return;
    }

    using Profile = NetworkConditions::Profile;
    shownConditions = conditions;
    const std::optional<Profile> profile = conditions.findProfile();
    const bool simulates = conditions != NetworkConditions();
    gui.set("profile", {{"selected", profile ? core::EnumNames<Profile>::name(*profile) : std::string_view()}});
    gui.set("conditions", {{"text", simulates ? NetworkToolsPlugin::describe(conditions) : std::string("The messages travel as the network of the device carries them.")}});
}

void NetworkWindow::showRecording(ui::Gui& gui) {
    if (shownRecording == tools.isRecording()) {
        return;
    }

    shownRecording = tools.isRecording();
    gui.set("record", {{"text", *shownRecording ? "Stop and save the recording" : "Record the match"}});
}

void NetworkWindow::showConnections(ui::Gui&) {
    tools.getWatch().readConnections(connections);
    std::vector<ui::CollectionItems::Item> items;
    items.reserve(connections.size());
    for (const PeerWatch::Connection& connection : connections) {
        items.push_back(describe(connection));
        items.back().id = std::to_string(items.size());
    }

    // clang-format off
    const bool same = std::ranges::equal(items, shownRows, [](const ui::CollectionItems::Item& item, const ui::CollectionItems::Item& shown) {
        return item.id == shown.id && item.fields == shown.fields;
    });
    // clang-format on
    if (same) {
        return;
    }

    shownRows = items;
    rows->assign(std::move(items));
}

ui::CollectionItems::Item NetworkWindow::describe(const PeerWatch::Connection& connection) {
    ui::CollectionItems::Item item;
    item.fields["local"] = std::to_string(connection.localPlayer);
    item.fields["player"] = std::to_string(connection.player);
    item.fields["path"] = connection.stats.relayed ? "Relayed" : "Direct";
    item.fields["roundTrip"] = std::format("{:.0f} ms", connection.stats.roundTrip * 1000.0);
    item.fields["jitter"] = std::format("{:.0f} ms", connection.jitter * 1000.0);
    item.fields["loss"] = std::format("{:.1f}%", connection.stats.loss * 100.0F);
    item.fields["sent"] = NetworkToolsPlugin::formatRate(connection.sentRate);
    item.fields["received"] = NetworkToolsPlugin::formatRate(connection.receivedRate);
    return item;
}

void NetworkWindow::hear(ui::Gui& gui, const ui::NodeEvent& event) {
    if (const auto* changed = event.as<ui::SegmentedControl::Changed>(); changed != nullptr && event.getId() == "profile") {
        if (const std::optional<NetworkConditions::Profile> profile = core::EnumNames<NetworkConditions::Profile>::fromName(changed->selected)) {
            tools.getWatch().setConditions(NetworkConditions::get(*profile));
        }

        return;
    }

    if (event.as<ui::Button::Clicked>() == nullptr || event.getId() != "record") {
        return;
    }

    std::string failure;
    try {
        tools.setRecording(!tools.isRecording());
    } catch (const std::exception& error) {
        failure = core::ExceptionText::describe(error);
    }

    gui.set("failure", {{"text", failure}, {"visible", !failure.empty()}});
}

} // namespace haylen::net
