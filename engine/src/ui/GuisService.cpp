#include "ui/GuisService.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/KindEvent.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/ContractGuiAnchor.hpp"
#include "ui/SurfacesService.hpp"

namespace haylen::ui {

GuisService::GuisService(Ui& owner, const SurfacesService& shownOn) : ui(owner), surfaces(shownOn), listeners([this](const std::shared_ptr<Listener>& listener) { leave(*listener); }) {}

void GuisService::start(const core::Owners& value) {
    owners = value;
    unmounted = core::ScopedConnection(ui.guiUnmounted.connect([this](const Gui& gui) { forget(gui); }));
}

void GuisService::clear() {
    unmounted.disconnect();
    listeners.clear();
    made.clear();
}

// A tree that the UI refuses, such as a kind it does not know or a GUI of the region placement, fails as invalid with the sentence of the UI.
HaylenHandle GuisService::mount(const core::Variant& tree, const GuisClient::Mount& options) {
    const core::Json definition = toJson(tree, "tree of a GUI");
    const core::Lifetime lifetime = owners->toLifetime(options.owner);
    std::shared_ptr<Gui> gui;
    try {
        gui = ui.createGui(definition, options.placement);
        ui.mount(gui, {.layer = options.layer, .surface = options.surface != 0 ? &surfaces.get(options.surface) : nullptr, .owner = lifetime});
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    dropUnmounted();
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
    requireNode(*found, node);
    const core::Json changes = toJson(properties, "properties of a node");
    try {
        found->set(node, changes);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

const core::Variant& GuisService::get(HaylenHandle gui, std::string_view node, std::string_view property) {
    const std::shared_ptr<Gui> found = find(gui);
    requireNode(*found, node);
    const KindDescriptor& kind = found->find(node)->getKindDescriptor();
    if (!property.empty() && kind.findProperty(property) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The property \"{}\" of {} does not exist.", property, PropertyReader::describeKind(kind.getKey())));
    }

    const core::Json properties = *found->getProperties(node);
    if (property.empty()) {
        answer = core::VariantJson::fromJson(properties);
        return answer;
    }

    const auto value = properties.find(property);
    answer = value != properties.end() ? core::VariantJson::fromJson(*value) : core::Variant();
    return answer;
}

// The new nodes report what the listeners of their ids hear, as the nodes that they replace did.
void GuisService::replaceChildren(HaylenHandle gui, std::string_view node, const core::Variant& children) {
    const std::shared_ptr<Gui> found = find(gui);
    requireNode(*found, node);
    const core::Json trees = toJson(children, "children of a node");
    try {
        found->replaceChildren(node, trees);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    for (const std::shared_ptr<Listener>& listener : listening) {
        if (listener->notice && listener->handle == gui && found->find(listener->node) != nullptr) {
            found->listen(listener->node, *listener->notice, true);
        }
    }
}

void GuisService::command(HaylenHandle gui, std::string_view node, std::string_view name, const core::Variant& arguments) {
    const std::shared_ptr<Gui> found = find(gui);
    requireNode(*found, node);
    const core::Json values = arguments.isNil() ? core::Json::object() : toJson(arguments, "arguments of a command");
    try {
        found->command(ui.getContext(*found), node, name, values);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void GuisService::show(HaylenHandle gui) {
    find(gui)->setVisible(true);
}

void GuisService::hide(HaylenHandle gui) {
    find(gui)->setVisible(false);
}

bool GuisService::isVisible(HaylenHandle gui) {
    return find(gui)->isVisible();
}

// The anchor holds the object before anything fails, so a refused call releases it too.
void GuisService::setAnchor(HaylenHandle gui, GuiAnchorClient anchor) {
    const auto placed = std::make_shared<ContractGuiAnchor>(anchor);
    const std::shared_ptr<Gui> found = find(gui);
    core::ContractError::asInvalidResult([&] { found->setAnchor(placed); });
}

void GuisService::clearAnchor(HaylenHandle gui) {
    find(gui)->setAnchor(nullptr);
}

HaylenHandle GuisService::listen(HaylenHandle gui, std::string_view node, std::string_view event, HaylenCallback listener, HaylenOwner owner) {
    const auto entry = std::make_shared<Listener>();
    entry->callback = core::ContractCallback(listener);
    entry->handle = gui;
    entry->node = node;
    entry->event = event;
    const core::Lifetime lifetime = owners->toLifetime(owner);
    const std::shared_ptr<Gui> found = find(gui);
    entry->gui = found;
    if (!node.empty()) {
        requireNode(*found, node);
    }

    requireEvent(*found, node, event);
    entry->notice = core::EnumNames<Component::Notice>::fromName(event);
    if (entry->notice && node.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A node reports the event \"{}\" only while somebody listens to it, so the listener needs the id of the node.", event));
    }

    if (entry->notice) {
        found->listen(node, *entry->notice, true);
    }

    connect(entry, lifetime);
    return entry->id;
}

HaylenHandle GuisService::listenAll(HaylenCallback listener, HaylenOwner owner) {
    const auto entry = std::make_shared<Listener>();
    entry->callback = core::ContractCallback(listener);
    connect(entry, owners->toLifetime(owner));
    return entry->id;
}

void GuisService::connect(const std::shared_ptr<Listener>& listener, const core::Lifetime& lifetime) {
    // clang-format off
    listener->connection = ui.events.connect([this, heard = std::weak_ptr<Listener>(listener)](Gui& source, const NodeEvent& reported) {
        // The listener may remove itself or unmount its GUI while it runs.
        const std::shared_ptr<Listener> hearing = heard.lock();
        if (hearing && (hearing->handle == 0 || hearing->gui.lock().get() == &source)) {
            hear(*hearing, hearing->handle != 0 ? hearing->handle : getHandle(source), reported);
        }
    });
    // clang-format on
    listening.push_back(listener);
    listener->id = listeners.add(listener, lifetime);
}

HaylenHandle GuisService::getHandle(Gui& gui) {
    HaylenHandle found = 0;
    // clang-format off
    made.forEach([&gui, &found](HaylenHandle handle, const std::weak_ptr<Gui>& entry) {
        if (entry.lock().get() == &gui) {
            found = handle;
        }
    });
    // clang-format on
    if (found != 0) {
        return found;
    }

    dropUnmounted();
    std::vector<std::shared_ptr<Gui>> mounted;
    ui.collectMounted(mounted);
    const auto shared = std::ranges::find(mounted, &gui, [](const std::shared_ptr<Gui>& entry) { return entry.get(); });
    return shared != mounted.end() ? made.add(*shared) : 0;
}

void GuisService::dropUnmounted() {
    // clang-format off
    made.removeIf([this](const std::weak_ptr<Gui>& entry) {
        const std::shared_ptr<Gui> held = entry.lock();
        return held == nullptr || !ui.isMounted(*held);
    });
    // clang-format on
}

// A listener without a node hears every node of the GUI, now and later, so it takes the event of any kind.
void GuisService::requireEvent(const Gui& gui, std::string_view node, std::string_view event) const {
    if (event.empty()) {
        return;
    }

    const ComponentRegistry& components = ui.getComponents();
    std::vector<const KindDescriptor*> kinds;
    if (node.empty()) {
        std::ranges::transform(components.getKinds(), std::back_inserter(kinds), [&components](const std::string& kind) { return components.findKind(kind); });
    } else {
        kinds = components.findReporting(gui.find(node)->getKind(), gui.getProperties(node).value_or(core::Json::object()).value("types", core::Json()));
    }

    core::SimilarName similar(event);
    for (const KindDescriptor* kind : kinds) {
        for (const KindDescriptor* level = kind; level != nullptr; level = level->getBase()) {
            for (const std::string_view known : level->getEventNames()) {
                if (known == event) {
                    return;
                }

                similar.offer(known);
            }
        }
    }

    const std::string kind = node.empty() ? std::string("No kind of node") : std::format("The node \"{}\" is {}, which", node, PropertyReader::describeKind(gui.find(node)->getKind()));
    throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("{} has {} event \"{}\".{}", kind, node.empty() ? "an" : "no", event, similar.getQuestion()));
}

void GuisService::removeListener(HaylenHandle listener) {
    listeners.remove(listener, std::format("The listener {} to the events of a GUI", listener));
}

void GuisService::hear(const Listener& listener, HaylenHandle gui, const NodeEvent& event) {
    const bool wanted = (listener.node.empty() || listener.node == event.getId()) && (listener.event.empty() || listener.event == event.getName());
    if (!wanted) {
        return;
    }

    GuisClient::Event heard{.gui = gui, .node = event.getId(), .name = event.getName(), .value = readFields(event)};
    if (const NodeEvent::Cell* cell = event.getCell()) {
        heard.part = cell->part;
        heard.item = cell->item;
        heard.hasIndex = cell->index.has_value();
        heard.index = static_cast<std::uint32_t>(cell->index.value_or(0));
        heard.cellType = cell->type;
    }

    listener.callback.invoke(GuisClient::Event::toC(heard).header);
}

core::Variant GuisService::readFields(const NodeEvent& event) {
    std::vector<std::pair<std::string, core::Variant>> fields;
    for (const core::TypeDescriptor* level = &event.getType(); level != nullptr; level = level->getBase()) {
        for (const core::TypeDescriptor::Property& property : level->getProperties()) {
            core::Variant value = event.getType().read(event.getValue(), property);
            if (value.isNil() || !value.canCross()) {
                continue;
            }

            if (property.isEnum()) {
                value = core::Variant::fromString(std::string(property.getEnumName(value.getInteger())));
            }

            fields.emplace_back(property.getName(), std::move(value));
        }
    }

    if (const KindEvent* told = event.as<KindEvent>()) {
        told->forEachField([&fields](const std::string& name, const core::Variant& value) { fields.emplace_back(name, value); });
    }

    return core::Variant::fromMap(std::move(fields));
}

void GuisService::requireNode(const Gui& gui, std::string_view node) {
    if (gui.find(node) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The GUI has no node with the id \"{}\".", node));
    }
}

void GuisService::leave(const Listener& listener) {
    std::erase_if(listening, [&listener](const std::shared_ptr<Listener>& entry) { return entry.get() == &listener; });
    core::Connection connection = listener.connection;
    connection.disconnect();

    const std::shared_ptr<Gui> gui = listener.gui.lock();
    if (!listener.notice || gui == nullptr || gui->isEnded() || gui->find(listener.node) == nullptr) {
        return;
    }

    const bool heard = std::ranges::any_of(listening, [&listener](const std::shared_ptr<Listener>& entry) { return entry->handle == listener.handle && entry->node == listener.node && entry->notice == listener.notice; });
    if (!heard) {
        gui->listen(listener.node, *listener.notice, false);
    }
}

void GuisService::forget(const Gui& gui) {
    std::vector<HaylenHandle> ended;
    for (const std::shared_ptr<Listener>& listener : listening) {
        if (listener->gui.lock().get() == &gui) {
            ended.push_back(listener->id);
        }
    }

    // The release of one listener may remove another.
    for (const HaylenHandle listener : ended) {
        if (listeners.find(listener) != nullptr) {
            removeListener(listener);
        }
    }
}

math::Rect2D GuisService::getBounds(HaylenHandle gui, std::string_view node) {
    const std::shared_ptr<Gui> found = find(gui);
    requireNode(*found, node);
    return ui.getContext(*found).toDesign(found->find(node)->getBounds());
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
