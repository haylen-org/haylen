#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/SlotMap.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/NavigationLink.hpp"
#include "haylen/ui/NavigationProvider.hpp"
#include "haylen/ui/NavigationTransition.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/Region.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::ui {

class GuisService;
class Screen;
class Ui;

// The provider of `haylen.ui.Navigation`, which goes back, shows messages and drives the stacks, tabs, splits and presentations of the screens of plugins through the navigation of the UI plugin. A handle goes stale once what it names closed or left, whoever closed it, and the end of the owner it was created with closes it.
class NavigationService final : public NavigationProvider {
  public:
    NavigationService(Ui& owner, GuisService& mounted) noexcept : ui(owner), guis(mounted) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(const core::Owners& value) noexcept {
        owners = value;
    }
    // Forgets every handle as the plugin stops, together with the end actions of their owners.
    void clear();

    [[nodiscard]] bool canGoBack() override;
    [[nodiscard]] bool goBack() override;
    [[nodiscard]] HaylenHandle showMessage(const core::Variant& properties, HaylenOwner owner) override;
    void updateMessage(HaylenHandle message, const core::Variant& properties) override;
    void dismissMessage(HaylenHandle message) override;
    void listenMessage(HaylenHandle message, NavigationClient::MessageEvent event, HaylenCallback heard, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle createStack(const NavigationClient::Stack& options) override;
    void setEdgeBack(NavigationClient::EdgeBack value) override;
    void push(HaylenHandle stack, ScreenClient screen, const NavigationClient::Transition& transition) override;
    void pop(HaylenHandle stack, const NavigationClient::Transition& transition) override;
    void popToRoot(HaylenHandle stack, const NavigationClient::Transition& transition) override;
    void replace(HaylenHandle stack, ScreenClient screen, const NavigationClient::Transition& transition) override;
    void closeStack(HaylenHandle stack) override;
    [[nodiscard]] HaylenHandle createTabs(const NavigationClient::Tabs& options) override;
    void selectTab(HaylenHandle tabs, std::string_view id) override;
    [[nodiscard]] HaylenHandle getTabStack(HaylenHandle tabs, std::string_view id) override;
    void closeTabs(HaylenHandle tabs) override;
    [[nodiscard]] HaylenHandle createSplit(const NavigationClient::Split& options) override;
    void showDetail(HaylenHandle split, ScreenClient screen, const NavigationClient::Transition& transition) override;
    void clearDetail(HaylenHandle split, const NavigationClient::Transition& transition) override;
    void setSplitLayout(HaylenHandle split, NavigationClient::SplitLayout layout) override;
    [[nodiscard]] HaylenHandle getSplitStack(HaylenHandle split) override;
    void closeSplit(HaylenHandle split) override;
    [[nodiscard]] HaylenHandle present(const NavigationClient::Presentation& options) override;
    void dismiss(HaylenHandle presentation) override;

    // The tabs or the stack of a handle, which throw `core::ContractError` as stale once they closed.
    [[nodiscard]] std::shared_ptr<NavigationTabs> getTabs(HaylenHandle tabs) const;
    [[nodiscard]] std::shared_ptr<NavigationStack> getStack(HaylenHandle stack) const;

    // How a presentation shows, with the values that a plugin leaves at 0, an empty style, a transparent color and no detents as the engine gives them to every presentation.
    [[nodiscard]] Presentation::Options toPresentation(const NavigationClient::PresentationOptions& options) const;

    // The transition of a change, or nothing for one that the change takes by itself.
    [[nodiscard]] static std::optional<NavigationTransition> toTransition(const NavigationClient::Transition& value);

  private:
    // What a handle names, and the end action of the owner that closes it.
    struct Entry {
        std::shared_ptr<NavigationLink> link;
        core::Connection ending;
    };

    HaylenHandle add(NavigationLink::Target target, const core::Lifetime& owner);
    [[nodiscard]] HaylenHandle adopt(const std::shared_ptr<NavigationStack>& stack);
    void close(HaylenHandle handle, std::string_view what);
    template <typename T> [[nodiscard]] std::shared_ptr<T> find(HaylenHandle handle, std::string_view what) const;

    [[nodiscard]] Region toRegion(HaylenHandle gui, std::string_view node) const;
    [[nodiscard]] std::shared_ptr<Screen> toScreen(ScreenClient screen) const;
    [[nodiscard]] std::shared_ptr<Screen> toOptionalScreen(ScreenClient screen) const;
    [[nodiscard]] static std::optional<bool> toEdgeBack(NavigationClient::EdgeBack value);
    [[nodiscard]] static core::Signal<Message&>& getSignal(Message& message, NavigationClient::MessageEvent event);
    template <typename Action> static auto refuseInvalid(Action&& action);
    template <typename To, typename From> [[nodiscard]] static To convert(From value, std::string_view what);

    Ui& ui;
    GuisService& guis;
    std::optional<core::Owners> owners;
    core::SlotMap<Entry> made;
};

} // namespace haylen::ui
