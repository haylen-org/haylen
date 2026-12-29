#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"
#include "haylen/ui/AccessibilityProviderProvider.hpp"
#include "haylen/ui/AccessibilityProvidersClient.hpp"
#include "haylen/ui/ComponentChildrenClient.hpp"
#include "haylen/ui/ComponentControlProvider.hpp"
#include "haylen/ui/ComponentKindProvider.hpp"
#include "haylen/ui/ComponentKindsClient.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/LayerProvider.hpp"
#include "haylen/ui/LayersClient.hpp"
#include "haylen/ui/MessageStyleClient.hpp"
#include "haylen/ui/MessageStyleProvider.hpp"
#include "haylen/ui/MessageStylesClient.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/NavigationEffectClient.hpp"
#include "haylen/ui/NavigationEffectProvider.hpp"
#include "haylen/ui/NavigationEffectsClient.hpp"
#include "haylen/ui/NodeState.hpp"
#include "haylen/ui/PainterClient.hpp"
#include "haylen/ui/PresentationStyleClient.hpp"
#include "haylen/ui/PresentationStyleProvider.hpp"
#include "haylen/ui/PresentationStylesClient.hpp"
#include "haylen/ui/ScreenProvider.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/TextInputSessionProvider.hpp"
#include "haylen/ui/TextInputSessionsClient.hpp"
#include "haylen/ui/ThemesClient.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "runtime/Process.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/Owners.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// Plugins of every language reach the GUIs, the themes, the navigation, the kinds of nodes, the layers and what screen readers read through the services of the contract.
class UiServicesTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The object of a node of the dial kind, whose level its plugin keeps.
    struct Dial {
        double level = 0.0;
        math::Rect2D arranged{};
    };

    // The accessors of the type `test.Dial`, which read and write the level of a dial.
    class DialAccessors final : public core::TypeAccessorsProvider {
      public:
        [[nodiscard]] const core::Variant& read(HaylenInstance target, std::uint32_t) override {
            value = core::Variant::fromNumber(static_cast<const Dial*>(target.pointer)->level);
            return value;
        }
        void write(HaylenInstance target, std::uint32_t, const core::Variant& written) override {
            static_cast<Dial*>(target.pointer)->level = written.getNumber();
        }
        [[nodiscard]] const core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
            return value;
        }
        [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
            return true;
        }

      private:
        core::Variant value;
    };

    // A kind of nodes that a plugin draws itself: a bar as wide as its level, which keeps the dials it made.
    class DialKind final : public ComponentKindProvider {
      public:
        explicit DialKind(std::uint32_t dialType) noexcept : type(dialType) {}

        [[nodiscard]] HaylenInstance create(const ComponentKindClient::Node&) override {
            dials.emplace_back();
            return {.type = type, .pointer = &dials.back()};
        }
        void destroy(HaylenInstance) noexcept override {
            ++destroyed;
        }
        [[nodiscard]] math::Vec2 measure(HaylenInstance node, math::Vec2, ComponentChildrenClient) override {
            return {static_cast<float>(static_cast<const Dial*>(node.pointer)->level) * 20.0F, 30.0F};
        }
        void arrange(HaylenInstance node, math::Rect2D bounds, ComponentChildrenClient) override {
            static_cast<Dial*>(node.pointer)->arranged = bounds;
        }
        void paint(HaylenInstance, PainterClient painter, math::Rect2D bounds) override {
            painter.fillRect(bounds, 4.0F, kColor);
        }

        static constexpr math::Color kColor{0.2F, 0.6F, 0.9F, 1.0F};
        std::uint32_t type = 0;
        std::deque<Dial> dials;
        int destroyed = 0;
    };

    // A kind of nodes that paints the box of its track and a needle in the color of its style property `needle`, which its styles set.
    class GaugeKind final : public ComponentKindProvider {
      public:
        explicit GaugeKind(std::uint32_t dialType) noexcept : type(dialType) {}

        [[nodiscard]] HaylenInstance create(const ComponentKindClient::Node&) override {
            dials.emplace_back();
            return {.type = type, .pointer = &dials.back()};
        }
        [[nodiscard]] math::Vec2 measure(HaylenInstance, math::Vec2, ComponentChildrenClient) override {
            return {100.0F, 20.0F};
        }
        void paint(HaylenInstance, PainterClient painter, math::Rect2D bounds) override {
            painter.drawBox("track", bounds);
            const float width = painter.getStyleNumber("", "needleWidth");
            painter.fillRect({bounds.x, bounds.y, width, bounds.height}, 0.0F, painter.getStyleColor("", "needle"));
            widths.push_back(width);
        }

        std::uint32_t type = 0;
        std::deque<Dial> dials;
        std::vector<float> widths;
    };

    // The object of a node of the shelf kind: whether its switch is on and the phases of the pointers it heard.
    struct Shelf {
        bool on = false;
        std::vector<platform::PointerPhase> phases;
    };

    // A kind of nodes that lays its children out in a row from the end to the start, as a plugin lays out a container of its own.
    class ShelfKind final : public ComponentKindProvider {
      public:
        explicit ShelfKind(std::uint32_t shelfType) noexcept : type(shelfType) {}

        [[nodiscard]] HaylenInstance create(const ComponentKindClient::Node&) override {
            shelves.emplace_back();
            return {.type = type, .pointer = &shelves.back()};
        }
        void destroy(HaylenInstance) noexcept override {
            ++destroyed;
        }
        [[nodiscard]] math::Vec2 measure(HaylenInstance, math::Vec2 available, ComponentChildrenClient children) override {
            math::Vec2 size{};
            for (std::uint32_t index = 0; index < children.getCount(); ++index) {
                const math::Vec2 child = children.measure(index, {-1.0F, available.y});
                size = {size.x + child.x, std::max(size.y, child.y)};
            }

            return size;
        }
        void arrange(HaylenInstance, math::Rect2D bounds, ComponentChildrenClient children) override {
            float end = bounds.x + bounds.width;
            for (std::uint32_t index = 0; index < children.getCount(); ++index) {
                const math::Vec2 child = children.measure(index, {-1.0F, bounds.height});
                end -= child.x;
                children.place(index, {end, bounds.y, child.x, child.y});
            }
        }
        void paint(HaylenInstance, PainterClient, math::Rect2D) override {}

        std::uint32_t type = 0;
        std::deque<Shelf> shelves;
        int destroyed = 0;
    };

    // The control of the shelf kind: a switch that the accept action turns on, which reads as one to screen readers and checks the node for its styles.
    class ShelfControl final : public ComponentControlProvider {
      public:
        void handlePointer(HaylenInstance node, const LayerClient::Pointer& event) override {
            static_cast<Shelf*>(node.pointer)->phases.push_back(event.phase);
        }
        [[nodiscard]] bool handleAction(HaylenInstance node, const LayerClient::Action& event) override {
            if (event.down) {
                pressed.push_back(event.action);
            }

            if (event.action != LayerClient::NavigationAction::Accept) {
                return false;
            }

            if (event.down) {
                auto& shelf = *static_cast<Shelf*>(node.pointer);
                shelf.on = !shelf.on;
                if (accepted) {
                    accepted();
                }
            }

            return true;
        }
        [[nodiscard]] std::uint32_t getStates(HaylenInstance node) override {
            return static_cast<const Shelf*>(node.pointer)->on ? 1U << static_cast<std::uint32_t>(NodeState::Checked) : 0U;
        }
        [[nodiscard]] bool describe(HaylenInstance node, AccessibilityElementsClient elements) override {
            const bool on = static_cast<const Shelf*>(node.pointer)->on;
            const std::uint32_t checked = on ? 1U << static_cast<std::uint32_t>(platform::AccessibilityClient::State::Checked) : 0U;
            elements.add({.role = platform::AccessibilityClient::Role::Switch, .label = "Shelf", .states = checked, .actions = platform::AccessibilityElement::Activate | platform::AccessibilityElement::Increment});
            return true;
        }

        std::function<void()> accepted;
        std::vector<LayerClient::NavigationAction> pressed;
    };

    // A screen of a plugin that shows a label of its name and records each step of its life.
    class Page final : public ScreenProvider {
      public:
        Page(std::string pageName, std::vector<std::string>& record) : name(std::move(pageName)), log(record) {}

        [[nodiscard]] const core::Variant& build() override {
            tree = toVariant(std::format(R"({{"kind": "label", "id": "{}", "text": "{}"}})", name, name));
            return tree;
        }
        void appear() noexcept override {
            log.push_back(name + " appear");
        }
        void appeared() noexcept override {
            log.push_back(name + " appeared");
        }
        void disappear() noexcept override {
            log.push_back(name + " disappear");
        }
        void disappeared() noexcept override {
            log.push_back(name + " disappeared");
        }
        void remove() noexcept override {
            log.push_back(name + " remove");
        }

      private:
        std::string name;
        std::vector<std::string>& log;
        core::Variant tree;
    };

    // An effect of a plugin that brings the screen up from 200 units under its place and keeps the distances it posed.
    class Lift final : public NavigationEffectProvider {
      public:
        [[nodiscard]] NavigationEffectClient::Pose pose(const NavigationEffectClient::Frame& frame) override {
            distances.push_back(frame.distance);
            return {.offset = {0.0F, 200.0F * frame.distance}, .scale = {1.0F, 1.0F}, .opacity = 1.0F, .tint = math::Color::white()};
        }

        std::vector<float> distances;
    };

    // A style of presentations of a plugin: a panel along the end edge of the safe area, as wide as the width that the presentation asks for, which fades in and may leave the app its input.
    class EndPanel final : public PresentationStyleProvider {
      public:
        [[nodiscard]] PresentationStyleClient::Traits describe() override {
            return {.effect = "fade", .duration = 0.0F, .modeless = true, .anchored = false};
        }
        [[nodiscard]] PresentationStyleClient::Layout layout(const PresentationStyleClient::Frame& frame) override {
            const float width = frame.width > 0.0F ? frame.width : 300.0F;
            const math::Rect2D panel{frame.safe.getRight() - width, frame.safe.y, width, frame.safe.height};
            return {.area = panel, .surface = panel, .grabber = {}, .arrowTip = {}, .behindScale = 1.0F, .backdrop = frame.modal, .shadow = true, .drag = PresentationStyleClient::Drag::None};
        }
    };

    // A style of messages of a plugin: a card that fills the width at the top and stays until something lets it go.
    class Bubble final : public MessageStyleProvider {
      public:
        [[nodiscard]] MessageStyleClient::Traits describe() override {
            return {.position = MessageStyleClient::Position::Top, .duration = 0.0F, .actionDuration = 0.0F, .limit = 1, .replaces = false, .fill = true, .corners = MessageStyleClient::Corners::Panel, .travel = MessageStyleClient::Travel::Height};
        }
    };

    // A layer of a plugin over an area, which takes the pointer there, keeps the phases it heard and paints its area.
    class Cover final : public LayerProvider {
      public:
        explicit Cover(const math::Rect2D& coverArea) noexcept : area(coverArea) {}

        [[nodiscard]] bool hitTest(math::Vec2 point) noexcept override {
            return area.contains(point);
        }
        [[nodiscard]] bool handlePointer(const LayerClient::Pointer& event) override {
            phases.push_back(event.phase);
            return area.contains(event.position);
        }
        [[nodiscard]] bool handleAction(const LayerClient::Action&) override {
            return takesActions;
        }
        void draw(PainterClient painter) override {
            painter.fillRect(area, 0.0F, kColor);
            ++draws;
        }

        static constexpr math::Color kColor{0.9F, 0.3F, 0.1F, 1.0F};
        math::Rect2D area;
        std::vector<platform::PointerPhase> phases;
        bool takesActions = false;
        int draws = 0;
    };

    // What screen readers read of a radar that a plugin draws, one blip, and the actions they asked of it.
    class Radar final : public AccessibilityProviderProvider {
      public:
        void describe(AccessibilityElementsClient elements) override {
            elements.add({.id = 7, .bounds = {20.0F, 20.0F, 40.0F, 40.0F}, .role = platform::AccessibilityClient::Role::Button, .label = "Blip", .actions = platform::AccessibilityElement::Activate});
        }
        [[nodiscard]] bool perform(std::uint64_t element, platform::AccessibilityClient::Action action) override {
            performed.emplace_back(element, action);
            return true;
        }

        std::vector<std::pair<std::uint64_t, platform::AccessibilityClient::Action>> performed;
    };

    // The field of a plugin that edits through the native text input, which keeps what it heard.
    class Entry final : public TextInputSessionProvider {
      public:
        void edit(std::string_view text, std::int32_t, std::int32_t selectionEnd) override {
            heard = text;
            caret = selectionEnd;
        }
        void act(platform::EventQueueClient::TextAction action) override {
            using Action = platform::EventQueueClient::TextAction;
            submits += action == Action::Submit ? 1 : 0;
            undos += action == Action::Undo ? 1 : 0;
            redos += action == Action::Redo ? 1 : 0;
        }
        void end() override {
            ++ends;
            if (ended) {
                ended();
            }
        }

        std::function<void()> ended;
        std::string heard;
        std::int32_t caret = 0;
        int submits = 0;
        int ends = 0;
        int undos = 0;
        int redos = 0;
    };

    // Registers the type of the dials with the level as a property that tools write.
    [[nodiscard]] std::uint32_t addDialType() {
        const std::array<HaylenCoreTypesProperty, 1> properties{core::TypesClient::Property::toC({.name = "level", .kind = core::TypesClient::Kind::Number, .access = core::TypesClient::Access::ReadWrite})};
        const core::TypesClient types = getEngine().getClient<core::TypesClient>();
        return types.add({.name = "test.Dial", .category = core::TypesClient::Category::Object, .properties = properties}, accessors.getClient());
    }

    [[nodiscard]] std::uint32_t addShelfType() {
        const core::TypesClient types = getEngine().getClient<core::TypesClient>();
        return types.add({.name = "test.Shelf", .category = core::TypesClient::Category::Object}, accessors.getClient());
    }

    [[nodiscard]] bool hasText(std::string_view content) {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        return std::ranges::any_of(drawn.texts, [content](const DrawListPlayer::DrawnText& text) { return text.content == content; });
    }

    [[nodiscard]] static bool logged(const std::vector<std::string>& log, std::string_view step) {
        return std::ranges::find(log, step) != log.end();
    }

    [[nodiscard]] bool drewColor(math::Color color) {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        return std::ranges::any_of(drawn.shapes, [&](const graphics2d::Shape2D& shape) { return shape.color == color; });
    }

    [[nodiscard]] const platform::AccessibilityElement& getElement(std::string_view label) {
        const auto& trees = getFixture().device().getAccessibilityTrees();
        if (trees.empty()) {
            throw std::runtime_error("The platform received no accessibility tree.");
        }

        const std::vector<platform::AccessibilityElement>& elements = trees.back().elements;
        const auto found = std::ranges::find(elements, label, &platform::AccessibilityElement::label);
        if (found == elements.end()) {
            throw std::runtime_error("The accessibility tree has no element \"" + std::string(label) + "\".");
        }

        return *found;
    }

    void SetUp() override {
        guis = GuisClient(getEngine().findObject(core::Names::intern(GuisClient::kName)));
        themes = ThemesClient(getEngine().findObject(core::Names::intern(ThemesClient::kName)));
        navigation = NavigationClient(getEngine().findObject(core::Names::intern(NavigationClient::kName)));
    }

    // The nodes of a kind end before the kind, which lives in the fixture as it lives in the object of a plugin.
    void TearDown() override {
        std::vector<std::shared_ptr<Gui>> mounted;
        getUi().collectMounted(mounted);
        for (const std::shared_ptr<Gui>& gui : mounted) {
            static_cast<void>(getUi().unmount(*gui));
        }
    }

    [[nodiscard]] static core::Variant toVariant(std::string_view json) {
        return core::VariantJson::fromJson(core::Json::parse(json));
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    GuisClient guis;
    ThemesClient themes;
    NavigationClient navigation;
    DialAccessors accessors;
    std::optional<DialKind> dialKind;
    std::optional<GaugeKind> gaugeKind;
    std::optional<ShelfKind> shelfKind;
    ShelfControl shelfControl;
};

// A plugin mounts a GUI from a tree of nodes, sets the properties of a node, reads where it lies and unmounts it, after which its handle is stale.
TEST_F(UiServicesTest, MountsAGuiFromATreeAndUnmountsIt) {
    const std::uint32_t before = guis.getCount();
    const core::Variant tree = toVariant(R"({"kind": "column", "children": [{"kind": "spacer", "id": "gap", "width": 40, "height": 30}]})");
    const HaylenHandle gui = guis.mount(tree, {.placement = Placement::Screen, .layer = 2, .owner = 0});
    frames();
    EXPECT_EQ(guis.getCount(), before + 1);
    EXPECT_EQ(guis.getBounds(gui, "gap").height, 30.0F);

    guis.set(gui, "gap", toVariant(R"({"height": 50})"));
    frames();
    EXPECT_EQ(guis.getBounds(gui, "gap").height, 50.0F);
    EXPECT_EQ(resultOf([&] { guis.set(gui, "missing", toVariant(R"({"height": 50})")); }), HAYLEN_RESULT_NOT_FOUND);

    guis.unmount(gui);
    EXPECT_EQ(guis.getCount(), before);
    EXPECT_EQ(resultOf([&] { static_cast<void>(guis.getBounds(gui, "gap")); }), HAYLEN_RESULT_STALE);
}

// A tree that the UI refuses fails as invalid, such as a kind that no plugin added or a GUI of the region placement, which only the navigation mounts.
TEST_F(UiServicesTest, RefusesATreeThatTheUiCannotMount) {
    EXPECT_EQ(resultOf([&] { static_cast<void>(guis.mount(toVariant(R"({"kind": "unknownKind"})"), {.placement = Placement::Safe, .layer = 0, .owner = 0})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(guis.mount(toVariant(R"({"kind": "column"})"), {.placement = Placement::Region, .layer = 0, .owner = 0})); }), HAYLEN_RESULT_INVALID);
}

// The theme on screen changes by name, and a name that the UI does not know fails without changing it.
TEST_F(UiServicesTest, PutsAThemeOnScreenByName) {
    themes.setActive("light", {.seconds = 0.0F});
    EXPECT_EQ(themes.getActive(), "light");
    EXPECT_EQ(getUi().getThemeName(), "light");
    EXPECT_FALSE(themes.isMoving());

    EXPECT_EQ(resultOf([&] { themes.setActive("missing", {.seconds = 0.0F}); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(resultOf([&] { themes.setActive("dark", {.seconds = -1.0F}); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(themes.getActive(), "light");
}

// The navigation shows a message that a plugin describes and refuses one without a text, an app without screens has nowhere to go back to, and a message takes no back.
TEST_F(UiServicesTest, ShowsAMessageAndGoesBackThroughTheNavigation) {
    EXPECT_FALSE(navigation.canGoBack());
    EXPECT_FALSE(navigation.goBack());

    static_cast<void>(navigation.showMessage(toVariant(R"({"text": "Saved."})"), 0));
    EXPECT_FALSE(navigation.canGoBack());
    EXPECT_FALSE(navigation.goBack());
    EXPECT_EQ(getUi().getNavigation().getMessages().size(), 1U);
    EXPECT_EQ(resultOf([&] { static_cast<void>(navigation.showMessage(toVariant(R"({"style": "toast"})"), 0)); }), HAYLEN_RESULT_INVALID);
}

// A plugin that offers to undo hears the press on the action of its message, changes what the message says while it shows and lets it go, and the end of the owner of a message takes it away.
TEST_F(UiServicesTest, HearsWhatThePersonDoesWithTheMessageOfAPlugin) {
    using Event = NavigationClient::MessageEvent;
    using Reason = NavigationClient::MessageReason;
    const auto lifetimes = getEngine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    std::vector<std::pair<Event, Reason>> heard;
    const auto listen = [&](HaylenHandle message, Event event) { navigation.listenMessage(message, event, core::ContractCallback::make<NavigationClient::MessageReport>([&heard](const NavigationClient::MessageReport& report) { heard.emplace_back(report.event, report.reason); }), 0); };

    const HaylenHandle removed = navigation.showMessage(toVariant(R"({"style": "snackbar", "text": "Removed.", "action": "Undo", "duration": 0})"), owner);
    listen(removed, Event::ActionPressed);
    listen(removed, Event::Dismissed);
    navigation.updateMessage(removed, toVariant(R"({"text": "Removed 2 photos."})"));
    frames(getTransitionFrames() * 2);
    ASSERT_TRUE(hasText("Removed 2 photos."));
    click(findDrawnText(getUi(), "Undo").origin + math::Vec2{4.0F, 4.0F});
    frames(getTransitionFrames() * 2);
    EXPECT_EQ(heard, (std::vector<std::pair<Event, Reason>>{{Event::ActionPressed, Reason::Action}, {Event::Dismissed, Reason::Action}}));
    EXPECT_EQ(resultOf([&] { navigation.dismissMessage(removed); }), HAYLEN_RESULT_STALE);

    heard.clear();
    const HaylenHandle upload = navigation.showMessage(toVariant(R"({"text": "Uploading", "duration": 0})"), owner);
    listen(upload, Event::Dismissed);
    frames(getTransitionFrames() * 2);
    navigation.dismissMessage(upload);
    frames(getTransitionFrames() * 2);
    EXPECT_FALSE(hasText("Uploading"));

    const HaylenHandle waiting = navigation.showMessage(toVariant(R"({"text": "Waiting", "duration": 0})"), owner);
    listen(waiting, Event::Dismissed);
    frames(getTransitionFrames() * 2);
    lifetimes.end(owner);
    frames(2);
    EXPECT_FALSE(hasText("Waiting"));
    EXPECT_EQ(heard, (std::vector<std::pair<Event, Reason>>{{Event::Dismissed, Reason::Dismissed}, {Event::Dismissed, Reason::Owner}}));
}

// A style that a plugin adds places the messages that name it, which keep it once it leaves, while a new message can no longer name it.
TEST_F(UiServicesTest, ShowsAMessageInTheStyleOfAPlugin) {
    Bubble style;
    const auto styles = getEngine().getClient<MessageStylesClient>();
    const HaylenHandle added = styles.add("test.bubble", style.getClient(), test::Owners::make(getEngine()));
    static_cast<void>(navigation.showMessage(toVariant(R"({"style": "test.bubble", "text": "Ana wrote"})"), 0));
    frames(kSettleFrames);
    ASSERT_TRUE(hasText("Ana wrote"));
    const math::Rect2D safe = getUi().getBackend().getLiftedSafeRect();
    EXPECT_LT(findDrawnText(getUi(), "Ana wrote").origin.y, safe.getCenter().y);

    styles.remove(added);
    frames(kSettleFrames);
    EXPECT_TRUE(hasText("Ana wrote"));
    EXPECT_EQ(resultOf([&] { static_cast<void>(navigation.showMessage(toVariant(R"({"style": "test.bubble", "text": "Ben wrote"})"), 0)); }), HAYLEN_RESULT_INVALID);
}

// A plugin shows its screens in a stack in the area of a node of its own GUI, each screen hears the steps of its life, and the end of the owner of the stack closes it with its screens.
TEST_F(UiServicesTest, ShowsTheScreensOfAPluginInAStack) {
    const auto lifetimes = getEngine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle frame = guis.mount(toVariant(R"({"kind": "column", "id": "area", "width": 800, "height": 600, "align": "stretch"})"), {.placement = Placement::Screen, .layer = 0, .owner = 0});
    std::vector<std::string> log;
    Page home("Home", log);
    Page detail("Detail", log);
    const HaylenHandle stack = navigation.createStack({.gui = frame, .node = "area", .root = home.getClient(), .owner = owner});
    frames(kSettleFrames);
    EXPECT_TRUE(hasText("Home"));
    EXPECT_TRUE(logged(log, "Home appeared"));

    navigation.push(stack, detail.getClient(), {.effect = "none"});
    frames(kSettleFrames);
    EXPECT_TRUE(hasText("Detail"));
    EXPECT_FALSE(hasText("Home"));
    EXPECT_TRUE(logged(log, "Home disappeared"));
    EXPECT_TRUE(navigation.canGoBack());
    EXPECT_EQ(resultOf([&] { navigation.push(stack, detail.getClient(), {.effect = "spin"}); }), HAYLEN_RESULT_INVALID);

    navigation.pop(stack, {.effect = "fade", .duration = 0.1F});
    frames(kSettleFrames);
    EXPECT_TRUE(hasText("Home"));
    EXPECT_TRUE(logged(log, "Detail remove"));

    lifetimes.end(owner);
    frames(kSettleFrames);
    EXPECT_TRUE(logged(log, "Home remove"));
    EXPECT_EQ(resultOf([&] { navigation.pop(stack, {}); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { static_cast<void>(navigation.createStack({.gui = frame, .node = "", .root = home.getClient(), .owner = 0})); }), HAYLEN_RESULT_INVALID);
}

// An effect that a plugin adds poses the screens of the transitions that name it, a transition whose effect leaves ends at once, and a change that names it once it left fails before anything moves.
TEST_F(UiServicesTest, PosesTheScreensOfATransitionWithTheEffectOfAPlugin) {
    const HaylenHandle frame = guis.mount(toVariant(R"({"kind": "column", "id": "area", "width": 800, "height": 600, "align": "stretch"})"), {.placement = Placement::Screen, .layer = 0, .owner = 0});
    std::vector<std::string> log;
    Page home("Home", log);
    Page detail("Detail", log);
    Page settings("Settings", log);
    const HaylenHandle stack = navigation.createStack({.gui = frame, .node = "area", .root = home.getClient(), .owner = 0});
    frames(kSettleFrames);
    const float top = findDrawnText(getUi(), "Home").origin.y;

    Lift lift;
    const auto effects = getEngine().getClient<NavigationEffectsClient>();
    const HaylenHandle added = effects.add("test.lift", lift.getClient(), test::Owners::make(getEngine()));
    navigation.push(stack, detail.getClient(), {.effect = "test.lift", .duration = 1.0F});
    frames(10);
    ASSERT_TRUE(hasText("Detail"));
    EXPECT_GT(findDrawnText(getUi(), "Detail").origin.y, top + 10.0F);

    // Each frame poses the screen that goes out, which leaves its place, before the one that comes in, which nears its place.
    ASSERT_GE(lift.distances.size(), 4U);
    EXPECT_LT(lift.distances.front(), lift.distances[lift.distances.size() - 2]);
    EXPECT_GT(lift.distances[1], lift.distances.back());

    // An effect that leaves while its transition plays ends the transition at once.
    effects.remove(added);
    const std::size_t asked = lift.distances.size();
    frames(2);
    EXPECT_FLOAT_EQ(findDrawnText(getUi(), "Detail").origin.y, top);
    EXPECT_FALSE(hasText("Home"));
    EXPECT_EQ(lift.distances.size(), asked);
    EXPECT_EQ(resultOf([&] { navigation.push(stack, settings.getClient(), {.effect = "test.lift"}); }), HAYLEN_RESULT_INVALID);
    frames(kSettleFrames);
    EXPECT_FALSE(hasText("Settings"));
    navigation.closeStack(stack);
}

// Tabs of a plugin keep a stack for each tab, a split shows a list and its detail in two areas, and a presentation shows a screen over every GUI until the plugin dismisses it.
TEST_F(UiServicesTest, ShowsTheScreensOfAPluginInTabsASplitAndAPresentation) {
    const HaylenHandle frame = guis.mount(toVariant(R"({"kind": "row", "width": 800, "height": 600, "align": "stretch", "children": [{"kind": "column", "id": "list", "grow": 1, "align": "stretch"}, {"kind": "column", "id": "detail", "grow": 1, "align": "stretch"}]})"), {.placement = Placement::Screen, .layer = 0, .owner = 0});
    std::vector<std::string> log;
    Page home("Home", log);
    Page search("Search", log);
    const std::array<HaylenUiNavigationTab, 2> tabs{NavigationClient::Tab::toC({.id = "home", .root = home.getClient()}), NavigationClient::Tab::toC({.id = "search", .root = search.getClient()})};
    const HaylenHandle tabbed = navigation.createTabs({.gui = frame, .node = "list", .tabs = tabs, .selected = "home", .owner = 0});
    frames(kSettleFrames);
    EXPECT_TRUE(hasText("Home"));

    navigation.selectTab(tabbed, "search");
    frames(kSettleFrames);
    EXPECT_TRUE(hasText("Search"));
    EXPECT_FALSE(hasText("Home"));
    const HaylenHandle searchStack = navigation.getTabStack(tabbed, "search");
    EXPECT_EQ(navigation.getTabStack(tabbed, "search"), searchStack);
    EXPECT_EQ(resultOf([&] { navigation.selectTab(tabbed, "missing"); }), HAYLEN_RESULT_NOT_FOUND);
    navigation.closeTabs(tabbed);
    EXPECT_EQ(resultOf([&] { navigation.pop(searchStack, {}); }), HAYLEN_RESULT_STALE);

    Page list("List", log);
    Page empty("Empty", log);
    Page item("Item", log);
    const HaylenHandle split = navigation.createSplit({.primaryGui = frame, .primaryNode = "list", .detailGui = frame, .detailNode = "detail", .root = list.getClient(), .placeholder = empty.getClient(), .layout = NavigationClient::SplitLayout::Expanded, .owner = 0});
    frames(kSettleFrames);
    EXPECT_TRUE(hasText("List"));
    EXPECT_TRUE(hasText("Empty"));

    navigation.showDetail(split, item.getClient(), {.effect = "none"});
    frames(kSettleFrames);
    EXPECT_TRUE(hasText("Item"));
    EXPECT_FALSE(hasText("Empty"));
    navigation.closeSplit(split);

    Page sheet("Sheet", log);
    const std::array<HaylenUiNavigationDetent, 1> detents{NavigationClient::Detent::toC({.kind = NavigationClient::DetentKind::Medium, .height = 0.0F})};
    const HaylenHandle presented = navigation.present({.screen = sheet.getClient(), .options = {.dismissible = true, .modal = true, .detents = detents}});
    frames(kSettleFrames);
    EXPECT_TRUE(hasText("Sheet"));
    ASSERT_EQ(getUi().getNavigation().getPresentations().size(), 1U);

    navigation.dismiss(presented);
    frames(kSettleFrames);
    EXPECT_FALSE(hasText("Sheet"));
    EXPECT_TRUE(logged(log, "Sheet remove"));
    EXPECT_EQ(resultOf([&] { navigation.dismiss(presented); }), HAYLEN_RESULT_STALE);
}

// A style that a plugin adds lays out the presentations that name it, and a presentation whose style leaves leaves at once.
TEST_F(UiServicesTest, LaysOutAPresentationWithTheStyleOfAPlugin) {
    std::vector<std::string> log;
    Page panel("Panel", log);
    EndPanel style;
    const auto styles = getEngine().getClient<PresentationStylesClient>();
    const HaylenHandle added = styles.add("test.endPanel", style.getClient(), test::Owners::make(getEngine()));
    static_cast<void>(navigation.present({.screen = panel.getClient(), .options = {.style = "test.endPanel", .dismissible = true, .modal = false, .width = 400.0F}}));
    frames(kSettleFrames);
    ASSERT_TRUE(hasText("Panel"));
    const math::Rect2D safe = getUi().getBackend().getLiftedSafeRect();
    EXPECT_GE(findDrawnText(getUi(), "Panel").origin.x, safe.getRight() - 400.0F);

    styles.remove(added);
    frames(kSettleFrames);
    EXPECT_FALSE(hasText("Panel"));
    EXPECT_TRUE(logged(log, "Panel remove"));
    Page later("Later", log);
    EXPECT_EQ(resultOf([&] { static_cast<void>(navigation.present({.screen = later.getClient(), .options = {.style = "test.endPanel", .dismissible = true, .modal = true}})); }), HAYLEN_RESULT_INVALID);
}

// A node of a kind of a plugin takes its typed properties from its JSON and from tools, measures and paints through the plugin, and the kind leaves with its owner.
TEST_F(UiServicesTest, AddsAKindOfNodesThatAPluginMeasuresAndPaints) {
    frames(1);
    const auto lifetimes = getEngine().getClient<core::LifetimesClient>();
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    const HaylenOwner owner = lifetimes.create({});
    DialKind& kind = dialKind.emplace(addDialType());
    const HaylenHandle handle = kinds.add("dial", {.type = kind.type}, kind.getClient(), owner);

    auto gui = mount(R"({"kind": "column", "align": "start", "children": [{"kind": "dial", "id": "volume", "level": 3}]})");
    frames(2);
    ASSERT_EQ(kind.dials.size(), 1U);
    EXPECT_DOUBLE_EQ(kind.dials.front().level, 3.0);
    EXPECT_FLOAT_EQ(getBounds(*gui, "volume").width, 60.0F);
    EXPECT_FLOAT_EQ(kind.dials.front().arranged.width, 60.0F);
    EXPECT_TRUE(drewColor(DialKind::kColor));

    // A change of the property, from the GUI or from a tool through the type registry, lays the node out again.
    gui->set("volume", {{"level", 5}});
    frames(2);
    EXPECT_FLOAT_EQ(getBounds(*gui, "volume").width, 100.0F);
    const std::optional<core::Json> properties = gui->getProperties("volume");
    ASSERT_TRUE(properties);
    EXPECT_EQ((*properties)["level"], 5.0);
    EXPECT_THROW(gui->set("volume", {{"level", "loud"}}), std::invalid_argument);

    const core::TypeDescriptor* type = getEngine().getTypes().find("test.Dial");
    ASSERT_NE(type, nullptr);
    const core::TypeDescriptor::Property* level = type->findProperty("level");
    ASSERT_NE(level, nullptr);
    getComponent(*gui, "volume").writeProperty(*level, core::Variant::fromNumber(1.0));
    frames(2);
    EXPECT_FLOAT_EQ(getBounds(*gui, "volume").width, 20.0F);

    EXPECT_TRUE(getUi().unmount(*gui));
    gui.reset();
    frames(2);
    EXPECT_EQ(kind.destroyed, static_cast<int>(kind.dials.size()));

    lifetimes.end(owner);
    EXPECT_THROW(static_cast<void>(mount(R"({"kind": "dial"})")), std::invalid_argument);
    EXPECT_EQ(resultOf([&] { kinds.remove(handle); }), HAYLEN_RESULT_STALE);
}

// An app may hold a GUI for longer than the UI runs, mounted or not, so the stop of the UI ends each one while the kinds of its nodes still exist.
TEST_F(UiServicesTest, EndsTheGuisThatAnAppStillHoldsAsItStops) {
    DialKind& kind = dialKind.emplace(addDialType());
    getEngine().getClient<ComponentKindsClient>().add("dial", {.type = kind.type}, kind.getClient(), getEngine().getClient<core::LifetimesClient>().create({}));
    const std::string tree = R"({"kind": "column", "children": [{"kind": "dial", "id": "volume", "level": 3}]})";
    const std::shared_ptr<Gui> mounted = mount(tree);
    const std::shared_ptr<Gui> closed = mount(tree);
    const std::shared_ptr<Gui> neverMounted = getUi().createGui(core::Json::parse(tree));
    EXPECT_TRUE(getUi().unmount(*closed));
    frames(2);
    ASSERT_EQ(kind.dials.size(), 3U);
    EXPECT_EQ(kind.destroyed, 0);

    getFixture().restart();
    EXPECT_EQ(kind.destroyed, 3);
    for (const std::shared_ptr<Gui>& gui : {mounted, closed, neverMounted}) {
        EXPECT_TRUE(gui->isEnded());
        try {
            gui->set("volume", {{"level", 5}});
            FAIL() << "An ended GUI has no node to change.";
        } catch (const std::logic_error& error) {
            EXPECT_STREQ(error.what(), "The UI has ended, so this GUI holds no nodes anymore.");
        }
    }
}

TEST_F(UiServicesTest, RefusesAKindThatReplacesNoneOrNamesNoType) {
    frames(1);
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    DialKind& kind = dialKind.emplace(addDialType());
    EXPECT_EQ(resultOf([&] { kinds.add("gauge", {.type = 1'000'000U}, kind.getClient(), test::Owners::make(getEngine())); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(resultOf([&] { kinds.add("gauge", {.type = kind.type, .replaces = true}, kind.getClient(), test::Owners::make(getEngine())); }), HAYLEN_RESULT_INVALID);
}

// A kind of a plugin declares style properties, which its style, the theme and the node set like the values of every node, and paints with them and with the boxes of its parts.
TEST_F(UiServicesTest, PaintsAKindOfAPluginWithTheStylePropertiesItDeclares) {
    frames(1);
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    GaugeKind& kind = gaugeKind.emplace(addDialType());
    const std::array<HaylenString, 1> parts{core::ContractValues::toC(std::string_view("track"))};
    const core::Variant properties = toVariant(R"({"needle": "#FF2E9E62", "needleWidth": 4})");
    const core::Variant styles = toVariant(R"({"style": {"track": {"background": "#FF112233"}}})");
    const HaylenHandle handle = kinds.add("gauge", {.type = kind.type, .parts = parts, .styleProperties = properties, .styles = styles}, kind.getClient(), test::Owners::make(getEngine()));

    auto gui = mount(R"({"kind": "column", "align": "start", "children": [{"kind": "gauge", "id": "fuel"}]})");
    frames(2);
    EXPECT_TRUE(drewColor(math::Color::fromRgba8(0x2E, 0x9E, 0x62)));
    EXPECT_TRUE(drewColor(math::Color::fromRgba8(0x11, 0x22, 0x33)));
    ASSERT_FALSE(kind.widths.empty());
    EXPECT_FLOAT_EQ(kind.widths.back(), 4.0F);

    // A style of the node sets the properties, and paints the node again in their new values.
    gui->set("fuel", {{"style", {{"properties", {{"needle", "#FFC0392B"}, {"needleWidth", 8}}}}}});
    frames(2);
    EXPECT_TRUE(drewColor(math::Color::fromRgba8(0xC0, 0x39, 0x2B)));
    EXPECT_FLOAT_EQ(kind.widths.back(), 8.0F);

    EXPECT_THROW(gui->set("fuel", {{"style", {{"properties", {{"needles", "#FFC0392B"}}}}}}), std::invalid_argument);
    EXPECT_THROW(gui->set("fuel", {{"style", {{"properties", {{"needle", 2}}}}}}), std::invalid_argument);
    EXPECT_EQ(resultOf([&] { kinds.add("meter", {.type = kind.type, .parts = parts, .styleProperties = toVariant(R"({"track": 1})")}, kind.getClient(), test::Owners::make(getEngine())); }), HAYLEN_RESULT_INVALID);
    kinds.remove(handle);
}

// The style properties of a kind of a plugin move through the transitions of its style from the value on the screen, by their names in "transitions" and in the "properties" of a "transition", and its paint receives the value of each frame.
TEST_F(UiServicesTest, MovesTheStylePropertiesOfAKindOfAPluginThroughItsTransitions) {
    frames(1);
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    GaugeKind& kind = gaugeKind.emplace(addDialType());
    const std::array<HaylenString, 1> parts{core::ContractValues::toC(std::string_view("track"))};
    const core::Variant properties = toVariant(R"({"needle": "#FF2E9E62", "needleWidth": 4})");
    const core::Variant styles = toVariant(R"({"style": {"transitions": {"needleWidth": {"duration": 0.2, "ease": [0, 0, 1, 1]}}}})");
    const HaylenHandle handle = kinds.add("gauge", {.type = kind.type, .parts = parts, .styleProperties = properties, .styles = styles}, kind.getClient(), test::Owners::make(getEngine()));

    auto gui = mount(R"({"kind": "column", "align": "start", "children": [{"kind": "gauge", "id": "fuel"}]})");
    frames(2);
    gui->set("fuel", core::Json::parse(R"({"style": {"properties": {"needle": "#FFC0392B", "needleWidth": 8}, "transition": {"duration": 0.2, "ease": [0, 0, 1, 1], "properties": ["needle"]}}})"));
    frames(4);
    ASSERT_FALSE(kind.widths.empty());
    EXPECT_GT(kind.widths.back(), 4.0F);
    EXPECT_LT(kind.widths.back(), 8.0F);
    EXPECT_FALSE(drewColor(math::Color::fromRgba8(0x2E, 0x9E, 0x62)));
    EXPECT_FALSE(drewColor(math::Color::fromRgba8(0xC0, 0x39, 0x2B)));

    frames(20);
    EXPECT_FLOAT_EQ(kind.widths.back(), 8.0F);
    EXPECT_TRUE(drewColor(math::Color::fromRgba8(0xC0, 0x39, 0x2B)));
    EXPECT_EQ(gui->getMotionCount(), 0U);

    EXPECT_THROW(gui->set("fuel", core::Json::parse(R"({"style": {"transitions": {"needles": 0.2}}})")), std::invalid_argument);
    kinds.remove(handle);
}

// A kind of a plugin lays out the children of its nodes, takes the focus, the pointer and the navigation actions as a control, sets the states that pick its styles and tells screen readers what it is.
TEST_F(UiServicesTest, AddsAContainerKindThatIsAControl) {
    frames(1);
    getEngine().getAccessibility().setTreeEnabled(true);
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    ShelfKind& kind = shelfKind.emplace(addShelfType());
    const HaylenHandle handle = kinds.add("shelf", {.type = kind.type, .childLimit = 2, .focusable = true, .control = shelfControl.getClient()}, kind.getClient(), test::Owners::make(getEngine()));

    auto gui = mount(R"({"kind": "column", "align": "start", "children": [{"kind": "shelf", "id": "shelf", "children": [{"kind": "spacer", "id": "first", "width": 40, "height": 30}, {"kind": "spacer", "id": "second", "width": 60, "height": 30}]}]})");
    frames(2);
    ASSERT_EQ(kind.shelves.size(), 1U);
    EXPECT_FLOAT_EQ(getBounds(*gui, "shelf").width, 100.0F);
    EXPECT_FLOAT_EQ(getBounds(*gui, "first").x - getBounds(*gui, "shelf").x, 60.0F);
    EXPECT_FLOAT_EQ(getBounds(*gui, "second").x, getBounds(*gui, "shelf").x);

    click(*gui, "shelf");
    frames(2);
    EXPECT_TRUE(isFocused(*gui, "shelf"));
    EXPECT_FALSE(kind.shelves.front().phases.empty());

    key(input::Key::Enter);
    frames(2);
    EXPECT_TRUE(kind.shelves.front().on);
    EXPECT_TRUE(getComponent(*gui, "shelf").getInteraction().has(InteractionState::State::Checked));
    const platform::AccessibilityElement& element = getElement("Shelf");
    EXPECT_EQ(element.role, platform::AccessibilityElement::Role::Switch);
    EXPECT_TRUE(element.has(platform::AccessibilityElement::Checked));
    kinds.remove(handle);
}

// A control of a plugin that shows the next page of a wizard replaces the node that still hears the key, which leaves only once it heard it.
TEST_F(UiServicesTest, AControlReplacesItsOwnNodeWhileItHearsAnInput) {
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    ShelfKind& kind = shelfKind.emplace(addShelfType());
    const HaylenHandle handle = kinds.add("shelf", {.type = kind.type, .childLimit = 2, .focusable = true, .control = shelfControl.getClient()}, kind.getClient(), test::Owners::make(getEngine()));
    const HaylenHandle wizard = guis.mount(toVariant(R"({"kind": "column", "id": "page", "children": [{"kind": "shelf", "id": "next", "width": 80, "height": 30}]})"), {.placement = Placement::Screen, .layer = 0, .owner = 0});
    int destroyedInside = -1;
    // clang-format off
    shelfControl.accepted = [&] {
        guis.replaceChildren(wizard, "page", toVariant(R"([{"kind": "spacer", "id": "last", "width": 40, "height": 30}])"));
        destroyedInside = kind.destroyed;
    };
    // clang-format on
    frames(2);
    click(guis.getBounds(wizard, "next").getCenter());
    frames(1);
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(destroyedInside, 0);
    EXPECT_EQ(kind.destroyed, 1);
    EXPECT_EQ(guis.getBounds(wizard, "last").height, 30.0F);
    guis.unmount(wizard);
    kinds.remove(handle);
}

// A control on a surface that hears a key opens another surface, such as the panel of what it shows, while the other surfaces of the frame still wait for their turn.
TEST_F(UiServicesTest, AControlOpensASurfaceWhileItHearsAnInput) {
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    ShelfKind& kind = shelfKind.emplace(addShelfType());
    const HaylenHandle handle = kinds.add("shelf", {.type = kind.type, .childLimit = 2, .focusable = true, .control = shelfControl.getClient()}, kind.getClient(), test::Owners::make(getEngine()));
    const std::shared_ptr<Surface> shelf = getUi().createSurface({.width = 300, .height = 200});
    const std::shared_ptr<Surface> board = getUi().createSurface({.width = 300, .height = 200});
    const std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(R"({"kind": "shelf", "id": "shelf", "autofocus": true, "width": 80, "height": 30})"));
    getUi().mount(gui, {.surface = shelf.get()});
    getUi().setFocusedSurface(shelf.get());
    std::shared_ptr<Surface> panel;
    shelfControl.accepted = [&] { panel = getUi().createSurface({.width = 300, .height = 200}); };
    frames(3);
    key(input::Key::Enter);
    ASSERT_NE(panel, nullptr);

    getUi().mount(getUi().createGui(core::Json::parse(R"({"kind": "label", "id": "price", "text": "12"})")), {.surface = panel.get()});
    frames(2);
    getUi().setFocusedSurface(nullptr);
    getUi().unmount(*gui);
    frames(1);
    kinds.remove(handle);
}

// The actions of a screen reader reach a control as those of a key do, before the GUIs lay out, so the control may replace its own node, while a layer above that takes accept keeps it from the control.
TEST_F(UiServicesTest, AScreenReaderActsOnAControlTheWayAKeyDoes) {
    using Element = platform::AccessibilityElement;
    using Action = LayerClient::NavigationAction;
    getFixture().device().setAccessibilityTreeWanted(true);
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    ShelfKind& kind = shelfKind.emplace(addShelfType());
    const HaylenHandle handle = kinds.add("shelf", {.type = kind.type, .childLimit = 2, .focusable = true, .control = shelfControl.getClient()}, kind.getClient(), test::Owners::make(getEngine()));
    const HaylenHandle wizard = guis.mount(toVariant(R"({"kind": "column", "id": "page", "children": [{"kind": "shelf", "id": "next", "width": 80, "height": 30}]})"), {.placement = Placement::Screen, .layer = 0, .owner = 0});
    shelfControl.accepted = [&] { guis.replaceChildren(wizard, "page", toVariant(R"([{"kind": "spacer", "id": "last", "width": 40, "height": 30}])")); };
    frames(2);
    const std::uint64_t next = getElement("Shelf").id;
    platform::SystemStateService& system = platform::Process::getCurrent().getSystemState();
    system.reportAccessibilityAction({.element = next, .action = Element::Increment});
    frames(1);
    EXPECT_EQ(shelfControl.pressed, std::vector<Action>({Action::Right}));

    const auto layers = getEngine().getClient<LayersClient>();
    Cover cover({});
    cover.takesActions = true;
    const HaylenHandle above = layers.add(cover.getClient(), 10, test::Owners::make(getEngine()));
    system.reportAccessibilityAction({.element = next, .action = Element::Activate});
    frames(1);
    EXPECT_EQ(shelfControl.pressed.size(), 1U);

    layers.remove(above);
    system.reportAccessibilityAction({.element = next, .action = Element::Activate});
    frames(2);
    EXPECT_EQ(shelfControl.pressed, std::vector<Action>({Action::Right, Action::Accept}));
    EXPECT_EQ(kind.destroyed, 1);
    EXPECT_EQ(guis.getBounds(wizard, "last").height, 30.0F);
    guis.unmount(wizard);
    kinds.remove(handle);
}

// A kind of a plugin that replaces a built-in kind builds the nodes of its name until it leaves, when the built-in kind builds them again.
TEST_F(UiServicesTest, ReplacesABuiltInKindWhileItLives) {
    frames(1);
    const auto lifetimes = getEngine().getClient<core::LifetimesClient>();
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    const HaylenOwner owner = lifetimes.create({});
    DialKind& kind = dialKind.emplace(addDialType());
    kinds.add("button", {.type = kind.type, .replaces = true}, kind.getClient(), owner);
    EXPECT_EQ(resultOf([&] { kinds.add("button", {.type = kind.type, .replaces = true}, kind.getClient(), test::Owners::make(getEngine())); }), HAYLEN_RESULT_INVALID);

    auto replaced = mount(R"({"kind": "column", "align": "start", "children": [{"kind": "button", "id": "dial", "level": 2}]})");
    frames(2);
    ASSERT_EQ(kind.dials.size(), 1U);
    EXPECT_FLOAT_EQ(getBounds(*replaced, "dial").width, 40.0F);

    lifetimes.end(owner);
    auto builtIn = mount(R"({"kind": "button", "id": "play", "text": "Play"})");
    frames(2);
    EXPECT_EQ(kind.dials.size(), 1U);
    EXPECT_GT(getBounds(*builtIn, "play").width, 0.0F);
}

// A kind of a plugin that takes the name of a built-in kind without replacing it builds the nodes that trees name short, while the full name and the GUIs of the engine keep the built-in kind, and a theme styles each one by its own name.
TEST_F(UiServicesTest, AnswersTheNameOfABuiltInKindWithoutReplacingIt) {
    frames(1);
    const auto kinds = getEngine().getClient<ComponentKindsClient>();
    DialKind& kind = dialKind.emplace(addDialType());
    const HaylenOwner owner = test::Owners::make(getEngine());
    kinds.add("button", {.type = kind.type}, kind.getClient(), owner);
    EXPECT_EQ(resultOf([&] { kinds.add("button", {.type = kind.type}, kind.getClient(), owner); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { kinds.add("haylen.gauge", {.type = kind.type}, kind.getClient(), owner); }), HAYLEN_RESULT_INVALID);

    getUi().addTheme(getEngine(), core::JsonReader(core::Json::parse(R"({"name": "wide", "components": {"button": {"width": 90}, "haylen.button": {"width": 210}}})"), "theme.json"));
    getUi().setTheme("wide");
    auto gui = mount(R"({"kind": "column", "align": "start", "alignItems": "start", "children": [{"kind": "button", "id": "dial", "level": 2}, {"kind": "haylen.button", "id": "play", "text": "Play"}]})");
    frames(2);
    ASSERT_EQ(kind.dials.size(), 1U);
    EXPECT_FLOAT_EQ(getBounds(*gui, "dial").width, 90.0F);
    EXPECT_FLOAT_EQ(getBounds(*gui, "play").width, 210.0F);
}

// A layer of a plugin takes the pointer from the GUIs under it and paints over them until it is removed.
TEST_F(UiServicesTest, AddsALayerThatTakesThePointerAndPaints) {
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "button", "id": "play", "text": "Play", "width": 300, "height": 120, "align": "start"}]})");
    frames(2);
    const auto layers = getEngine().getClient<LayersClient>();
    Cover cover(getBounds(*gui, "play"));
    const HaylenHandle handle = layers.add(cover.getClient(), 10, test::Owners::make(getEngine()));
    frames(1);
    EXPECT_GT(cover.draws, 0);

    click(cover.area.getCenter());
    EXPECT_EQ(countEvents("play:click"), 0U);
    EXPECT_TRUE(std::ranges::find(cover.phases, platform::PointerPhase::Down) != cover.phases.end());
    EXPECT_TRUE(std::ranges::find(cover.phases, platform::PointerPhase::Up) != cover.phases.end());

    layers.remove(handle);
    EXPECT_EQ(resultOf([&] { layers.remove(handle); }), HAYLEN_RESULT_STALE);
    click(cover.area.getCenter());
    EXPECT_EQ(countEvents("play:click"), 1U);
}

// The elements of a provider lie under a group with its label, and the actions of a screen reader on them reach the provider by the ids it gave them.
TEST_F(UiServicesTest, GraftsTheElementsOfAnAccessibilityProvider) {
    getFixture().device().setAccessibilityTreeWanted(true);
    frames(1);
    const auto providers = getEngine().getClient<AccessibilityProvidersClient>();
    Radar radar;
    const HaylenHandle handle = providers.add("Radar", radar.getClient(), test::Owners::make(getEngine()));
    frames(2);
    const platform::AccessibilityElement& blip = getElement("Blip");
    EXPECT_EQ(blip.parent, getElement("Radar").id);
    EXPECT_EQ(blip.role, platform::AccessibilityElement::Role::Button);

    platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = blip.id, .action = platform::AccessibilityElement::Activate});
    frames(2);
    ASSERT_EQ(radar.performed.size(), 1U);
    EXPECT_EQ(radar.performed.front(), std::make_pair(std::uint64_t{7}, platform::AccessibilityClient::Action::Activate));

    EXPECT_EQ(resultOf([&] { providers.add("", radar.getClient(), test::Owners::make(getEngine())); }), HAYLEN_RESULT_INVALID);
    providers.remove(handle);
    frames(2);
    EXPECT_THROW(static_cast<void>(getElement("Blip")), std::runtime_error);
}

// A field of a plugin edits through the native field of the platform before the GUIs hear its edits, and ends when a field of a GUI takes the input.
TEST_F(UiServicesTest, EditsTheFieldOfAPluginThroughTheNativeTextInput) {
    getFixture().device().setNativeTextInput(true);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "width": 300}]})");
    frames(2);
    const auto sessions = getEngine().getClient<TextInputSessionsClient>();
    Entry entry;
    const HaylenHandle handle = sessions.add({.id = 900, .revision = 1, .text = "Ada", .selectionStart = 3, .selectionEnd = 3}, entry.getClient(), test::Owners::make(getEngine()));
    const platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    ASSERT_FALSE(input.getPublished().empty());
    EXPECT_EQ(input.getPublished().back().id, 900U);
    EXPECT_TRUE(input.isEditing());

    getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = 900, .revision = 1, .text = "Ada L", .selectionStart = 5, .selectionEnd = 5}});
    frames();
    EXPECT_EQ(entry.heard, "Ada L");
    EXPECT_EQ(entry.caret, 5);
    getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = 900}, .textAction = platform::TextInput::Action::Submit});
    frames();
    EXPECT_EQ(entry.submits, 1);
    EXPECT_EQ(resultOf([&] { sessions.update(handle, {.id = 901}); }), HAYLEN_RESULT_INVALID);

    // A tap on a field of a GUI takes the input, and the session hears that its editing ended.
    click(*gui, "name");
    frames(2);
    EXPECT_EQ(entry.ends, 1);
    EXPECT_EQ(resultOf([&] { sessions.remove(handle); }), HAYLEN_RESULT_STALE);
    EXPECT_NE(input.getPublished().back().id, 900U);
    EXPECT_TRUE(input.isEditing());

    // A new session takes the input from the field of the GUI, which lets it go without closing it.
    const HaylenHandle again = sessions.add({.id = 900, .revision = 2, .text = "Ada"}, entry.getClient(), test::Owners::make(getEngine()));
    frames(3);
    EXPECT_EQ(input.getPublished().back().id, 900U);
    EXPECT_TRUE(input.isEditing());
    sessions.remove(again);
    EXPECT_FALSE(input.isEditing());
    EXPECT_EQ(entry.ends, 1);
}

// A plugin that opens its next field as it hears that another plugin took the input takes it over in its turn, so one session edits and every other one heard its end.
TEST_F(UiServicesTest, ASessionThatOpensAsAnotherOneEndsTakesTheInputInItsTurn) {
    frames(1);
    const auto sessions = getEngine().getClient<TextInputSessionsClient>();
    Entry chat;
    Entry next;
    Entry search;
    HaylenHandle last = 0;
    chat.ended = [&] { last = sessions.add({.id = 902, .revision = 1, .text = "Next"}, next.getClient(), test::Owners::make(getEngine())); };
    sessions.add({.id = 900, .revision = 1, .text = "Hi"}, chat.getClient(), test::Owners::make(getEngine()));
    const HaylenHandle searching = sessions.add({.id = 901, .revision = 1, .text = "Sea"}, search.getClient(), test::Owners::make(getEngine()));
    EXPECT_EQ(chat.ends, 1);
    EXPECT_EQ(search.ends, 1);
    EXPECT_EQ(resultOf([&] { sessions.remove(searching); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(next.ends, 0);
    sessions.remove(last);
}

// The session steps through the edits of the field of a plugin that keeps no history, also where a native field edits it, and hands the undo and the redo to a plugin that tells what it can undo itself, such as an editor of a whole document.
TEST_F(UiServicesTest, UndoesInTheFieldOfAPluginOrLeavesItToThePlugin) {
    using Action = platform::TextInput::Action;
    getFixture().device().setNativeTextInput(true);
    frames(1);
    const auto sessions = getEngine().getClient<TextInputSessionsClient>();
    Entry entry;
    const HaylenHandle handle = sessions.add({.id = 900, .revision = 1, .text = "Ada", .selectionStart = 3, .selectionEnd = 3}, entry.getClient(), test::Owners::make(getEngine()));
    const platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    EXPECT_FALSE(input.getPublished().back().options.canUndo);
    // clang-format off
    const auto act = [&](Action action) {
        getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = 900}, .textAction = action});
        frames();
    };
    // clang-format on

    const std::uint64_t revision = input.getPublished().back().revision;
    getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = 900, .revision = revision, .text = "Ada L", .selectionStart = 5, .selectionEnd = 5}});
    frames();
    EXPECT_TRUE(input.getPublished().back().options.canUndo);
    EXPECT_EQ(input.getPublished().back().revision, revision);

    act(Action::Undo);
    EXPECT_EQ(entry.heard, "Ada");
    EXPECT_EQ(input.getPublished().back().text, "Ada");
    EXPECT_NE(input.getPublished().back().revision, revision);
    act(Action::Redo);
    EXPECT_EQ(entry.heard, "Ada L");
    EXPECT_EQ(entry.undos + entry.redos, 0);

    sessions.update(handle, {.id = 900, .revision = 2, .text = "Ada L", .selectionStart = 5, .selectionEnd = 5, .canUndo = true});
    EXPECT_TRUE(input.getPublished().back().options.canUndo);
    EXPECT_FALSE(input.getPublished().back().options.canRedo);
    act(Action::Undo);
    act(Action::Redo);
    EXPECT_EQ(entry.undos, 1);
    EXPECT_EQ(entry.redos, 1);
    EXPECT_EQ(entry.heard, "Ada L");
}

// Where the platform has no native field, as on the desktops, a field of a plugin edits from the characters and the keys of the window, as a field of a GUI does.
TEST_F(UiServicesTest, EditsTheFieldOfAPluginFromTheCharactersAndKeysOfTheWindow) {
    frames(1);
    const auto sessions = getEngine().getClient<TextInputSessionsClient>();
    Entry entry;
    EXPECT_EQ(resultOf([&] { sessions.add({.id = 0}, entry.getClient(), test::Owners::make(getEngine())); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { sessions.add({.id = 900, .selectionStart = -1}, entry.getClient(), test::Owners::make(getEngine())); }), HAYLEN_RESULT_INVALID);

    const HaylenHandle handle = sessions.add({.id = 900, .revision = 1, .text = "Ada", .selectionStart = 3, .selectionEnd = 3}, entry.getClient(), test::Owners::make(getEngine()));
    const platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    EXPECT_TRUE(input.isEditing());
    type(U" L");
    EXPECT_EQ(entry.heard, "Ada L");
    EXPECT_EQ(entry.caret, 5);
    key(input::Key::Backspace);
    EXPECT_EQ(entry.heard, "Ada ");
    EXPECT_EQ(entry.caret, 4);

    // The plugin moves the caret itself, and the keys edit from there.
    sessions.update(handle, {.id = 900, .revision = 2, .text = "Ada ", .selectionStart = 0, .selectionEnd = 0});
    key(input::Key::Delete);
    EXPECT_EQ(entry.heard, "da ");
    EXPECT_EQ(entry.caret, 0);

    key(input::Key::Enter);
    EXPECT_EQ(entry.submits, 1);
    key(input::Key::Escape);
    EXPECT_EQ(entry.ends, 1);
    EXPECT_FALSE(input.isEditing());
    EXPECT_EQ(resultOf([&] { sessions.remove(handle); }), HAYLEN_RESULT_STALE);
}

} // namespace haylen::ui
