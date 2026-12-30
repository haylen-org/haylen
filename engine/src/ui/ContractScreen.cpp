#include "ui/ContractScreen.hpp"

#include <stdexcept>
#include <string>

#include "core/VariantJson.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::ui {

ContractScreen::ContractScreen(Ui& owner, ScreenClient client) : ui(owner), screen(client) {
    setName(std::string(screen.getName()));
}

// The GUI of the screen shares the focus with the GUIs around it, such as the bars of the app, as the screens of every language do.
std::shared_ptr<Gui> ContractScreen::build(core::Engine&, Placement placement) {
    core::Json tree;
    try {
        tree = core::VariantJson::toJson(screen.build());
    } catch (const std::invalid_argument&) {
        throw std::invalid_argument("The tree of a screen of a plugin holds a value that has no form in a GUI, such as an object of the app. Give it only booleans, numbers, text, lists and maps.");
    }

    std::shared_ptr<Gui> built = ui.createGui(tree, placement);
    built->setSharedFocus(true);
    return built;
}

void ContractScreen::appear(core::Engine&) {
    screen.appear();
}

void ContractScreen::appeared(core::Engine&) {
    screen.appeared();
}

void ContractScreen::disappear(core::Engine&) {
    screen.disappear();
}

void ContractScreen::disappeared(core::Engine&) {
    screen.disappeared();
}

void ContractScreen::update(core::Engine&, float deltaSeconds) {
    screen.update(deltaSeconds);
}

bool ContractScreen::back(core::Engine&) {
    return screen.back();
}

void ContractScreen::remove(core::Engine&) {
    screen.remove();
}

} // namespace haylen::ui
