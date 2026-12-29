#include "ui/Hud.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/Nodes.hpp"

namespace marble {

using haylen::core::Json;
using haylen::ui::Gui;
using haylen::ui::NodeEvent;
using haylen::ui::Ui;

Hud::Hud(haylen::core::Engine& engine, const std::shared_ptr<haylen::core::Scene>& scene) {
    Ui& ui = engine.getService<Ui>();
    gui = ui.createGui(makeTree(), haylen::ui::Placement::Safe);
    ui.mount(gui, {.scene = scene, .owner = scene->getLifetime()});

    // Escape and the back button reach the root of the interface as a cancel, once nothing over it took them.
    // clang-format off
    listening = haylen::core::ScopedConnection(ui.events.connect([this](Gui& source, const NodeEvent& event) {
        if (&source == gui.get() && (event.getName() == "click" || event.getName() == "cancel")) {
            pausePressed.emit();
        }
    }));
    // clang-format on
}

Json Hud::makeTree() {
    const Json world{{"kind", "playArea"}, {"id", "world"}, {"align", "stretch"}, {"autofocus", true}, {"focusRing", false}, {"accessibilityLabel", Nodes::text("play.world")}};
    const Json shade{{"kind", "panel"}, {"id", "shade"}, {"anchor", "stretch"}, {"anchorTo", "screen"}, {"pointer", "none"}, {"visible", false}, {"style", makeShade(0.0F)}};

    const Json spacer{{"kind", "spacer"}, {"grow", 1}};
    const Json pause = Nodes::with(Nodes::iconButton("pause", "pause", "pause.title"), {{"focusable", false}});
    const Json top = Nodes::with(Nodes::row(10, {makeCount("time", "clock", 186), makeCount("coins", "coin", 176), spacer, pause}), {{"align", "stretch"}});
    const Json news = Nodes::with(Nodes::caption("news", "title"), {{"visible", false}});

    const Json stick{{"kind", "touchStick"}, {"action", "roll"}, {"radius", 82}, {"mode", "floating"}, {"touchOnly", true}, {"grow", 1}, {"maxWidth", 620}, {"height", 320}, {"align", "end"}};
    const Json hop{{"kind", "touchButton"}, {"action", "hop"}, {"image", "ui/icons/hop.webp"}, {"size", 132}, {"touchOnly", true}, {"align", "end"}, {"accessibilityLabel", Nodes::text("play.hop")}};
    const Json touch = Nodes::with(Nodes::row(0, {stick, hop}), {{"align", "stretch"}, {"alignItems", "end"}, {"justify", "spaceBetween"}});

    const Json frame = Nodes::with(Nodes::column(16, {top, news, spacer, touch}), {{"align", "stretch"}, {"padding", 14}});
    return {{"kind", "stack"}, {"align", "stretch"}, {"children", {world, shade, frame}}};
}

Json Hud::makeCount(std::string_view id, std::string_view icon, float width) {
    const Json number = Nodes::with(Nodes::label("", "button"), {{"id", id}, {"grow", 1}, {"wrap", false}});
    return {{"kind", "card"}, {"width", width}, {"pointer", "none"}, {"children", {Nodes::row(8, {Nodes::icon(icon, 40), number})}}};
}

// The white of the clouds, which reaches into the corners of the screen.
Json Hud::makeShade(float opacity) {
    return {{"background", "#FFFFFFFF"}, {"radius", 0}, {"opacity", opacity}};
}

void Hud::show(const Run& run) {
    std::string clock = Nodes::formatTime(run.getTime());
    if (clock != time) {
        time = std::move(clock);
        gui->set("time", {{"text", time}});
    }

    std::string count = std::format("{}/{}", run.getCoins(), run.getCoinTotal());
    if (count != coins) {
        coins = std::move(count);
        gui->set("coins", {{"text", coins}});
    }
}

void Hud::say(const Json& text, float seconds) {
    newsLeft = seconds;
    gui->set("news", {{"text", text}, {"visible", true}});
}

void Hud::update(float seconds) {
    if (newsLeft <= 0.0F) {
        return;
    }

    newsLeft -= seconds;
    if (newsLeft <= 0.0F) {
        gui->set("news", {{"visible", false}});
    }
}

void Hud::cover(float share) {
    const float next = std::clamp(share, 0.0F, 1.0F);
    if (next != covered) {
        covered = next;
        gui->set("shade", {{"visible", covered > 0.0F}, {"style", makeShade(covered)}});
    }
}

} // namespace marble
