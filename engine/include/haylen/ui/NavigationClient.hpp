// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `dd2684a82c827805d7da27e7dc8821f7ef598842161f1141f604420e3cf80838`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.Navigation`, which calls the table of its provider. The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages.
class NavigationClient final {
  public:
    // How a split lays out its list and its detail.
    enum class SplitLayout : std::uint32_t {
        Expanded,
        Collapsed,
    };

    // How a sheet shows on a wide screen.
    enum class SheetSize : std::uint32_t {
        Form,
        Page,
    };

    // What the height of a detent follows.
    enum class DetentKind : std::uint32_t {
        Medium,
        Large,
        Fit,
        Height,
    };

    // Whether a sheet shows its grabber.
    enum class Grabber : std::uint32_t {
        Auto,
        Shown,
        Hidden,
    };

    // Whether a finger that drags from the edge where the interface starts takes the top screen of a stack back.
    enum class EdgeBack : std::uint32_t {
        Auto,
        On,
        Off,
    };

    // What happens to a message.
    enum class MessageEvent : std::uint32_t {
        Appeared,
        ActionPressed,
        Tapped,
        Dismissed,
    };

    // Why a message left.
    enum class MessageReason : std::uint32_t {
        Timeout,
        Tapped,
        Closed,
        Swiped,
        Action,
        Dismissed,
        Replaced,
        Owner,
    };

    // How the screens of a change move.
    struct Transition {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_TRANSITION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.Transition";

        std::string_view effect{};
        float duration{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationTransition toC(const Transition& value) noexcept {
            HaylenUiNavigationTransition result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.effect = haylen::core::ContractValues::toC(value.effect);
            result.duration = value.duration;
            return result;
        }
        [[nodiscard]] static Transition fromC(const HaylenUiNavigationTransition& value) noexcept {
            Transition result;
            result.effect = haylen::core::ContractValues::fromC(value.effect);
            result.duration = value.duration;
            result.next = value.header.next;
            return result;
        }
    };

    // How a stack shows its screens.
    struct Stack {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_STACK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.Stack";

        HaylenHandle gui{};
        std::string_view node{};
        ScreenClient root{};
        NavigationClient::EdgeBack edgeBack{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationStack toC(const Stack& value) noexcept {
            HaylenUiNavigationStack result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.gui = value.gui;
            result.node = haylen::core::ContractValues::toC(value.node);
            result.root = value.root.getObject();
            result.edgeBack = static_cast<std::uint32_t>(value.edgeBack);
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Stack fromC(const HaylenUiNavigationStack& value) noexcept {
            Stack result;
            result.gui = value.gui;
            result.node = haylen::core::ContractValues::fromC(value.node);
            result.root = ScreenClient(value.root);
            result.edgeBack = static_cast<NavigationClient::EdgeBack>(value.edgeBack);
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // A tab and the root screen of its stack.
    struct Tab {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_TAB_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.Tab";

        std::string_view id{};
        ScreenClient root{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationTab toC(const Tab& value) noexcept {
            HaylenUiNavigationTab result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = haylen::core::ContractValues::toC(value.id);
            result.root = value.root.getObject();
            return result;
        }
        [[nodiscard]] static Tab fromC(const HaylenUiNavigationTab& value) noexcept {
            Tab result;
            result.id = haylen::core::ContractValues::fromC(value.id);
            result.root = ScreenClient(value.root);
            result.next = value.header.next;
            return result;
        }
    };

    // How tabs show their stacks.
    struct Tabs {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_TABS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.Tabs";

        HaylenHandle gui{};
        std::string_view node{};
        std::span<const HaylenUiNavigationTab> tabs{};
        std::string_view selected{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationTabs toC(const Tabs& value) noexcept {
            HaylenUiNavigationTabs result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.gui = value.gui;
            result.node = haylen::core::ContractValues::toC(value.node);
            result.tabs = value.tabs.data();
            result.tabsCount = value.tabs.size();
            result.selected = haylen::core::ContractValues::toC(value.selected);
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Tabs fromC(const HaylenUiNavigationTabs& value) noexcept {
            Tabs result;
            result.gui = value.gui;
            result.node = haylen::core::ContractValues::fromC(value.node);
            result.tabs = value.tabsCount == 0 ? std::span<const HaylenUiNavigationTab>() : std::span<const HaylenUiNavigationTab>(value.tabs, value.tabsCount);
            result.selected = haylen::core::ContractValues::fromC(value.selected);
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // How a split shows a list and its detail.
    struct Split {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_SPLIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.Split";

        HaylenHandle primaryGui{};
        std::string_view primaryNode{};
        HaylenHandle detailGui{};
        std::string_view detailNode{};
        ScreenClient root{};
        ScreenClient placeholder{};
        NavigationClient::SplitLayout layout{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationSplit toC(const Split& value) noexcept {
            HaylenUiNavigationSplit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.primaryGui = value.primaryGui;
            result.primaryNode = haylen::core::ContractValues::toC(value.primaryNode);
            result.detailGui = value.detailGui;
            result.detailNode = haylen::core::ContractValues::toC(value.detailNode);
            result.root = value.root.getObject();
            result.placeholder = value.placeholder.getObject();
            result.layout = static_cast<std::uint32_t>(value.layout);
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Split fromC(const HaylenUiNavigationSplit& value) noexcept {
            Split result;
            result.primaryGui = value.primaryGui;
            result.primaryNode = haylen::core::ContractValues::fromC(value.primaryNode);
            result.detailGui = value.detailGui;
            result.detailNode = haylen::core::ContractValues::fromC(value.detailNode);
            result.root = ScreenClient(value.root);
            result.placeholder = ScreenClient(value.placeholder);
            result.layout = static_cast<NavigationClient::SplitLayout>(value.layout);
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // A height a sheet rests at.
    struct Detent {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_DETENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.Detent";

        NavigationClient::DetentKind kind{};
        float height{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationDetent toC(const Detent& value) noexcept {
            HaylenUiNavigationDetent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.height = value.height;
            return result;
        }
        [[nodiscard]] static Detent fromC(const HaylenUiNavigationDetent& value) noexcept {
            Detent result;
            result.kind = static_cast<NavigationClient::DetentKind>(value.kind);
            result.height = value.height;
            result.next = value.header.next;
            return result;
        }
    };

    // How a presentation shows its screen.
    struct PresentationOptions {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_PRESENTATION_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.PresentationOptions";

        std::string_view style{};
        NavigationClient::Transition transition{};
        bool dismissible{};
        bool modal{};
        bool contentDrags{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        float blur{};
        float opacity{};
        float maxWidth{};
        float maxHeight{};
        NavigationClient::SheetSize size{};
        std::span<const HaylenUiNavigationDetent> detents{};
        std::uint32_t detent{};
        NavigationClient::Grabber grabber{};
        float width{};
        HaylenHandle anchorGui{};
        std::string_view anchorNode{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationPresentationOptions toC(const PresentationOptions& value) noexcept {
            HaylenUiNavigationPresentationOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.style = haylen::core::ContractValues::toC(value.style);
            result.transition = NavigationClient::Transition::toC(value.transition);
            result.dismissible = value.dismissible;
            result.modal = value.modal;
            result.contentDrags = value.contentDrags;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.blur = value.blur;
            result.opacity = value.opacity;
            result.maxWidth = value.maxWidth;
            result.maxHeight = value.maxHeight;
            result.size = static_cast<std::uint32_t>(value.size);
            result.detents = value.detents.data();
            result.detentsCount = value.detents.size();
            result.detent = value.detent;
            result.grabber = static_cast<std::uint32_t>(value.grabber);
            result.width = value.width;
            result.anchorGui = value.anchorGui;
            result.anchorNode = haylen::core::ContractValues::toC(value.anchorNode);
            return result;
        }
        [[nodiscard]] static PresentationOptions fromC(const HaylenUiNavigationPresentationOptions& value) noexcept {
            PresentationOptions result;
            result.style = haylen::core::ContractValues::fromC(value.style);
            result.transition = NavigationClient::Transition::fromC(value.transition);
            result.dismissible = value.dismissible;
            result.modal = value.modal;
            result.contentDrags = value.contentDrags;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.blur = value.blur;
            result.opacity = value.opacity;
            result.maxWidth = value.maxWidth;
            result.maxHeight = value.maxHeight;
            result.size = static_cast<NavigationClient::SheetSize>(value.size);
            result.detents = value.detentsCount == 0 ? std::span<const HaylenUiNavigationDetent>() : std::span<const HaylenUiNavigationDetent>(value.detents, value.detentsCount);
            result.detent = value.detent;
            result.grabber = static_cast<NavigationClient::Grabber>(value.grabber);
            result.width = value.width;
            result.anchorGui = value.anchorGui;
            result.anchorNode = haylen::core::ContractValues::fromC(value.anchorNode);
            result.next = value.header.next;
            return result;
        }
    };

    // A screen to present over every GUI.
    struct Presentation {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_PRESENTATION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.Presentation";

        ScreenClient screen{};
        NavigationClient::PresentationOptions options{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationPresentation toC(const Presentation& value) noexcept {
            HaylenUiNavigationPresentation result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.screen = value.screen.getObject();
            result.options = NavigationClient::PresentationOptions::toC(value.options);
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Presentation fromC(const HaylenUiNavigationPresentation& value) noexcept {
            Presentation result;
            result.screen = ScreenClient(value.screen);
            result.options = NavigationClient::PresentationOptions::fromC(value.options);
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // What happened to a message.
    struct MessageReport {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_MESSAGE_REPORT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.MessageReport";

        HaylenHandle message{};
        NavigationClient::MessageEvent event{};
        NavigationClient::MessageReason reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationMessageReport toC(const MessageReport& value) noexcept {
            HaylenUiNavigationMessageReport result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.message = value.message;
            result.event = static_cast<std::uint32_t>(value.event);
            result.reason = static_cast<std::uint32_t>(value.reason);
            return result;
        }
        [[nodiscard]] static MessageReport fromC(const HaylenUiNavigationMessageReport& value) noexcept {
            MessageReport result;
            result.message = value.message;
            result.event = static_cast<NavigationClient::MessageEvent>(value.event);
            result.reason = static_cast<NavigationClient::MessageReason>(value.reason);
            result.next = value.header.next;
            return result;
        }
    };

    // A screen of a stack, a tab, a split or a presentation shows and its transition ended, whoever made it. It arrives right before the screen hears `appeared`.
    struct ScreenAppeared {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_SCREEN_APPEARED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.ScreenAppeared";

        std::string_view name{};
        std::string_view location{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationScreenAppeared toC(const ScreenAppeared& value) noexcept {
            HaylenUiNavigationScreenAppeared result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.location = haylen::core::ContractValues::toC(value.location);
            return result;
        }
        [[nodiscard]] static ScreenAppeared fromC(const HaylenUiNavigationScreenAppeared& value) noexcept {
            ScreenAppeared result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.location = haylen::core::ContractValues::fromC(value.location);
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "ScreenAppeared";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenUiNavigationScreenAppeared*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.name)));
                    break;
                case 1:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.location)));
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"ScreenAppeared\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"ScreenAppeared\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"ScreenAppeared\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 2> properties{{
                haylen::core::TypesClient::Property::toC({.name = "name", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "location", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const ScreenAppeared& published, std::string_view channel) {
            HaylenUiNavigationScreenAppeared form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    // A screen no longer shows, as another one covers it, its tab hides or it left. It arrives right before the screen hears `disappeared`.
    struct ScreenDisappeared {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_SCREEN_DISAPPEARED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Navigation.ScreenDisappeared";

        std::string_view name{};
        std::string_view location{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationScreenDisappeared toC(const ScreenDisappeared& value) noexcept {
            HaylenUiNavigationScreenDisappeared result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.location = haylen::core::ContractValues::toC(value.location);
            return result;
        }
        [[nodiscard]] static ScreenDisappeared fromC(const HaylenUiNavigationScreenDisappeared& value) noexcept {
            ScreenDisappeared result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.location = haylen::core::ContractValues::fromC(value.location);
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "ScreenDisappeared";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenUiNavigationScreenDisappeared*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.name)));
                    break;
                case 1:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.location)));
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"ScreenDisappeared\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"ScreenDisappeared\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"ScreenDisappeared\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 2> properties{{
                haylen::core::TypesClient::Property::toC({.name = "name", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "location", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const ScreenDisappeared& published, std::string_view channel) {
            HaylenUiNavigationScreenDisappeared form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    static constexpr std::string_view kName = "haylen.ui.Navigation";

    NavigationClient() = default;
    explicit NavigationClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiNavigationTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool canGoBack() const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->canGoBack(self, &result, failure.getError());
        failure.check(code, kName, "canGoBack");
        return result;
    }

    [[nodiscard]] bool goBack() const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->goBack(self, &result, failure.getError());
        failure.check(code, kName, "goBack");
        return result;
    }

    [[nodiscard]] HaylenHandle showMessage(const haylen::core::Variant& properties, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->showMessage(self, haylen::core::ContractValues::toC(properties), owner, &result, failure.getError());
        failure.check(code, kName, "showMessage");
        return result;
    }

    void updateMessage(HaylenHandle message, const haylen::core::Variant& properties) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->updateMessage(self, message, haylen::core::ContractValues::toC(properties), failure.getError());
        failure.check(code, kName, "updateMessage");
    }

    void dismissMessage(HaylenHandle message) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->dismissMessage(self, message, failure.getError());
        failure.check(code, kName, "dismissMessage");
    }

    void listenMessage(HaylenHandle message, NavigationClient::MessageEvent event, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listenMessage(self, message, static_cast<std::uint32_t>(event), heard, owner, failure.getError());
        failure.check(code, kName, "listenMessage");
    }

    [[nodiscard]] HaylenHandle createStack(const NavigationClient::Stack& options) const {
        const HaylenUiNavigationStack optionsValue = NavigationClient::Stack::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createStack(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createStack");
        return result;
    }

    void push(HaylenHandle stack, ScreenClient screen, const NavigationClient::Transition& transition) const {
        const HaylenUiNavigationTransition transitionValue = NavigationClient::Transition::toC(transition);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->push(self, stack, screen.getObject(), &transitionValue, failure.getError());
        failure.check(code, kName, "push");
    }

    void pop(HaylenHandle stack, const NavigationClient::Transition& transition) const {
        const HaylenUiNavigationTransition transitionValue = NavigationClient::Transition::toC(transition);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pop(self, stack, &transitionValue, failure.getError());
        failure.check(code, kName, "pop");
    }

    void popToRoot(HaylenHandle stack, const NavigationClient::Transition& transition) const {
        const HaylenUiNavigationTransition transitionValue = NavigationClient::Transition::toC(transition);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->popToRoot(self, stack, &transitionValue, failure.getError());
        failure.check(code, kName, "popToRoot");
    }

    void replace(HaylenHandle stack, ScreenClient screen, const NavigationClient::Transition& transition) const {
        const HaylenUiNavigationTransition transitionValue = NavigationClient::Transition::toC(transition);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->replace(self, stack, screen.getObject(), &transitionValue, failure.getError());
        failure.check(code, kName, "replace");
    }

    void setEdgeBack(NavigationClient::EdgeBack value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setEdgeBack(self, static_cast<std::uint32_t>(value), failure.getError());
        failure.check(code, kName, "setEdgeBack");
    }

    void closeStack(HaylenHandle stack) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->closeStack(self, stack, failure.getError());
        failure.check(code, kName, "closeStack");
    }

    [[nodiscard]] HaylenHandle createTabs(const NavigationClient::Tabs& options) const {
        const HaylenUiNavigationTabs optionsValue = NavigationClient::Tabs::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createTabs(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createTabs");
        return result;
    }

    void selectTab(HaylenHandle tabs, std::string_view id) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->selectTab(self, tabs, haylen::core::ContractValues::toC(id), failure.getError());
        failure.check(code, kName, "selectTab");
    }

    [[nodiscard]] HaylenHandle getTabStack(HaylenHandle tabs, std::string_view id) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTabStack(self, tabs, haylen::core::ContractValues::toC(id), &result, failure.getError());
        failure.check(code, kName, "getTabStack");
        return result;
    }

    void closeTabs(HaylenHandle tabs) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->closeTabs(self, tabs, failure.getError());
        failure.check(code, kName, "closeTabs");
    }

    [[nodiscard]] HaylenHandle createSplit(const NavigationClient::Split& options) const {
        const HaylenUiNavigationSplit optionsValue = NavigationClient::Split::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createSplit(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createSplit");
        return result;
    }

    void showDetail(HaylenHandle split, ScreenClient screen, const NavigationClient::Transition& transition) const {
        const HaylenUiNavigationTransition transitionValue = NavigationClient::Transition::toC(transition);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->showDetail(self, split, screen.getObject(), &transitionValue, failure.getError());
        failure.check(code, kName, "showDetail");
    }

    void clearDetail(HaylenHandle split, const NavigationClient::Transition& transition) const {
        const HaylenUiNavigationTransition transitionValue = NavigationClient::Transition::toC(transition);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clearDetail(self, split, &transitionValue, failure.getError());
        failure.check(code, kName, "clearDetail");
    }

    void setSplitLayout(HaylenHandle split, NavigationClient::SplitLayout layout) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSplitLayout(self, split, static_cast<std::uint32_t>(layout), failure.getError());
        failure.check(code, kName, "setSplitLayout");
    }

    [[nodiscard]] HaylenHandle getSplitStack(HaylenHandle split) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSplitStack(self, split, &result, failure.getError());
        failure.check(code, kName, "getSplitStack");
        return result;
    }

    void closeSplit(HaylenHandle split) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->closeSplit(self, split, failure.getError());
        failure.check(code, kName, "closeSplit");
    }

    [[nodiscard]] HaylenHandle present(const NavigationClient::Presentation& options) const {
        const HaylenUiNavigationPresentation optionsValue = NavigationClient::Presentation::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->present(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "present");
        return result;
    }

    void dismiss(HaylenHandle presentation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->dismiss(self, presentation, failure.getError());
        failure.check(code, kName, "dismiss");
    }

  private:
    const HaylenUiNavigationTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::NavigationClient::SplitLayout> : EnumTable<haylen::ui::NavigationClient::SplitLayout> {
    static constexpr std::array<Entry, 2> kNames{{{"expanded", Value::Expanded}, {"collapsed", Value::Collapsed}}};
};

template <> struct EnumNames<haylen::ui::NavigationClient::SheetSize> : EnumTable<haylen::ui::NavigationClient::SheetSize> {
    static constexpr std::array<Entry, 2> kNames{{{"form", Value::Form}, {"page", Value::Page}}};
};

template <> struct EnumNames<haylen::ui::NavigationClient::DetentKind> : EnumTable<haylen::ui::NavigationClient::DetentKind> {
    static constexpr std::array<Entry, 4> kNames{{{"medium", Value::Medium}, {"large", Value::Large}, {"fit", Value::Fit}, {"height", Value::Height}}};
};

template <> struct EnumNames<haylen::ui::NavigationClient::Grabber> : EnumTable<haylen::ui::NavigationClient::Grabber> {
    static constexpr std::array<Entry, 3> kNames{{{"auto", Value::Auto}, {"shown", Value::Shown}, {"hidden", Value::Hidden}}};
};

template <> struct EnumNames<haylen::ui::NavigationClient::EdgeBack> : EnumTable<haylen::ui::NavigationClient::EdgeBack> {
    static constexpr std::array<Entry, 3> kNames{{{"auto", Value::Auto}, {"on", Value::On}, {"off", Value::Off}}};
};

template <> struct EnumNames<haylen::ui::NavigationClient::MessageEvent> : EnumTable<haylen::ui::NavigationClient::MessageEvent> {
    static constexpr std::array<Entry, 4> kNames{{{"appeared", Value::Appeared}, {"actionPressed", Value::ActionPressed}, {"tapped", Value::Tapped}, {"dismissed", Value::Dismissed}}};
};

template <> struct EnumNames<haylen::ui::NavigationClient::MessageReason> : EnumTable<haylen::ui::NavigationClient::MessageReason> {
    static constexpr std::array<Entry, 8> kNames{{{"timeout", Value::Timeout}, {"tapped", Value::Tapped}, {"closed", Value::Closed}, {"swiped", Value::Swiped}, {"action", Value::Action}, {"dismissed", Value::Dismissed}, {"replaced", Value::Replaced}, {"owner", Value::Owner}}};
};

} // namespace haylen::core
