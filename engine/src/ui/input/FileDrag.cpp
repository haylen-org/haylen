#include "ui/input/FileDrag.hpp"

#include <string>

#include "haylen/ui/Gui.hpp"

namespace haylen::ui {

void FileDrag::move(const GuiLayer::FileTarget& target, math::Vec2 point) {
    const bool same = target.node != nullptr && target.gui == gui.lock() && target.node->getHandle() == node;
    if (!same) {
        leave();
    }

    if (target.node == nullptr) {
        return;
    }

    if (!same) {
        gui = target.gui;
        node = target.node->getHandle();
        if (target.node->isListening(Component::Notice::FilesEnter)) {
            target.gui->emit(*target.node, Component::FilesEntered{.x = point.x, .y = point.y});
        }
    } else if (point != last && target.node->isListening(Component::Notice::FilesOver)) {
        target.gui->emit(*target.node, Component::FilesOver{.x = point.x, .y = point.y});
    }

    last = point;
}

void FileDrag::leave() {
    const std::shared_ptr<Gui> over = gui.lock();
    const Component* left = over ? over->findNode(node) : nullptr;
    gui.reset();
    node = {};
    if (left != nullptr && left->isListening(Component::Notice::FilesLeave)) {
        over->emit(*left, Component::FilesLeft{});
    }
}

bool FileDrag::drop(const GuiLayer::FileTarget& target, std::span<const core::Engine::FilesDropped::File> files, math::Vec2 point) {
    move(target, point);
    gui.reset();
    node = {};
    if (target.node == nullptr) {
        return false;
    }

    Component::FilesDropped dropped{.files = {}, .x = point.x, .y = point.y};
    dropped.files.reserve(files.size());
    for (const core::Engine::FilesDropped::File& file : files) {
        dropped.files.push_back({.path = std::string(file.path), .name = std::string(file.name)});
    }

    target.gui->emit(*target.node, dropped);
    return true;
}

} // namespace haylen::ui
