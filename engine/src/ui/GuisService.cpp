#include "ui/GuisService.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::ui {

// A tree that the UI refuses, such as a kind it does not know or a GUI of the region placement, fails as invalid with the sentence of the UI.
HaylenHandle GuisService::mount(const core::Variant& tree, const GuisClient::Mount& options) {
    const core::Json definition = toJson(tree, "tree of a GUI");
    const core::Lifetime lifetime = lifetimes->toLifetime(options.owner);
    std::shared_ptr<Gui> gui;
    try {
        gui = ui.createGui(definition, options.placement);
        ui.mount(gui, options.layer, nullptr, lifetime);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    // The handles of GUIs that unmounted in other ways leave with the next GUI that mounts.
    // clang-format off
    made.removeIf([this](const std::weak_ptr<Gui>& entry) {
        const std::shared_ptr<Gui> held = entry.lock();
        return held == nullptr || !ui.isMounted(*held);
    });
    // clang-format on
    return made.add(gui);
}

void GuisService::unmount(HaylenHandle gui) {
    const std::shared_ptr<Gui> found = find(gui);
    if (!ui.unmount(*found)) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The GUI still binds the cells of a collection, so it cannot unmount. Let the collection go first.");
    }

    made.remove(gui);
}

void GuisService::set(HaylenHandle gui, std::string_view node, const core::Variant& properties) {
    const std::shared_ptr<Gui> found = find(gui);
    if (found->find(node) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The GUI has no node with the id \"{}\".", node));
    }

    const core::Json changes = toJson(properties, "properties of a node");
    try {
        found->set(node, changes);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

math::Rect2D GuisService::getBounds(HaylenHandle gui, std::string_view node) {
    const std::shared_ptr<Gui> found = find(gui);
    const Component* component = found->find(node);
    if (component == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The GUI has no node with the id \"{}\".", node));
    }

    return component->getBounds();
}

std::uint32_t GuisService::getCount() noexcept {
    return static_cast<std::uint32_t>(ui.countMounted());
}

// A GUI that unmounted in any way, by its owner, by a script or by this service, leaves its handle stale.
std::shared_ptr<Gui> GuisService::find(HaylenHandle gui) const {
    const std::weak_ptr<Gui>* found = made.find(gui);
    std::shared_ptr<Gui> mounted = found != nullptr ? found->lock() : nullptr;
    if (!mounted || !ui.isMounted(*mounted)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The GUI {} is no longer mounted.", gui));
    }

    return mounted;
}

core::Json GuisService::toJson(const core::Variant& value, std::string_view what) {
    try {
        return core::VariantJson::toJson(value);
    } catch (const std::invalid_argument&) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} holds a value that has no form in a GUI, such as an object of the app. Give it only booleans, numbers, text, lists and maps.", what));
    }
}

} // namespace haylen::ui
