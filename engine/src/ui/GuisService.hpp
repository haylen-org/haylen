#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/SlotMap.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/GuisProvider.hpp"

namespace haylen::ui {

class Gui;
class NodeEvent;
class SurfacesService;
class Ui;

// The provider of `haylen.ui.Guis`, which mounts the GUIs that plugins build from trees of nodes into the UI plugin, changes them and hands plugins the events of their nodes. The handle of a GUI goes stale and its listeners leave once the GUI unmounted, whoever unmounted it.
class GuisService final : public GuisProvider {
  public:
    GuisService(Ui& owner, const SurfacesService& shownOn);

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(const core::Owners& value);
    void clear();

    [[nodiscard]] HaylenHandle mount(const core::Variant& tree, const GuisClient::Mount& options) override;
    void unmount(HaylenHandle gui) override;
    void set(HaylenHandle gui, std::string_view node, const core::Variant& properties) override;
    [[nodiscard]] const core::Variant& get(HaylenHandle gui, std::string_view node, std::string_view property) override;
    void replaceChildren(HaylenHandle gui, std::string_view node, const core::Variant& children) override;
    void command(HaylenHandle gui, std::string_view node, std::string_view name, const core::Variant& arguments) override;
    void show(HaylenHandle gui) override;
    void hide(HaylenHandle gui) override;
    [[nodiscard]] bool isVisible(HaylenHandle gui) override;
    void setAnchor(HaylenHandle gui, GuiAnchorClient anchor) override;
    void clearAnchor(HaylenHandle gui) override;
    HaylenHandle listen(HaylenHandle gui, std::string_view node, std::string_view event, HaylenCallback listener, HaylenOwner owner) override;
    HaylenHandle listenAll(HaylenCallback listener, HaylenOwner owner) override;
    void removeListener(HaylenHandle listener) override;
    [[nodiscard]] math::Rect2D getBounds(HaylenHandle gui, std::string_view node) override;
    [[nodiscard]] std::uint32_t getCount() noexcept override;

    // The GUI of a handle, which throws as stale once the GUI unmounted.
    [[nodiscard]] std::shared_ptr<Gui> find(HaylenHandle gui) const;

  private:
    // What a plugin hears of the nodes of a GUI, with its own handle, that of the GUI, or 0 for every GUI of the app, and the notice of an event that its node reports only while somebody listens.
    struct Listener {
        core::ContractCallback callback;
        HaylenHandle id = 0;
        HaylenHandle handle = 0;
        std::weak_ptr<Gui> gui;
        std::string node;
        std::string event;
        std::optional<Component::Notice> notice;
        core::Connection connection;
    };

    [[nodiscard]] static core::Json toJson(const core::Variant& value, std::string_view what);

    // The fields of an event by their names, without the ones that only native code reads.
    [[nodiscard]] static core::Variant readFields(const NodeEvent& event);
    static void hear(const Listener& listener, HaylenHandle gui, const NodeEvent& event);

    // Connects a listener to the events of the UI and keeps it until its owner ends.
    void connect(const std::shared_ptr<Listener>& listener, const core::Lifetime& lifetime);

    // The handle of a mounted GUI, which gets one the first time a plugin hears it, such as a GUI of the app, or 0 for a GUI that already unmounted.
    [[nodiscard]] HaylenHandle getHandle(Gui& gui);

    // Lets go of the handles of the GUIs that unmounted in other ways than through this service.
    void dropUnmounted();
    static void requireNode(const Gui& gui, std::string_view node);

    // Fails for an event that the node never reports, or that no kind of node reports when the name of the node is empty.
    void requireEvent(const Gui& gui, std::string_view node, std::string_view event) const;

    // Lets the node of a listener that leaves stop reporting its notice, unless another listener still hears it.
    void leave(const Listener& listener);
    void forget(const Gui& gui);

    Ui& ui;
    const SurfacesService& surfaces;
    std::optional<core::Owners> owners;
    core::SlotMap<std::weak_ptr<Gui>> made;
    core::OwnedEntries<std::shared_ptr<Listener>> listeners;

    // The listeners that stay, to find those of one GUI or one node.
    std::vector<std::shared_ptr<Listener>> listening;
    core::ScopedConnection unmounted;

    // The answer of `get`, whose text the caller reads until its next call.
    core::Variant answer;
};

} // namespace haylen::ui
