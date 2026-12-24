#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"
#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/TestApplication.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A `runtimeView` shows an embedded app, sizes it to itself or fits its picture, and hands it the pointer in pixels of its surface and, while it has the focus, the keys.
class RuntimeViewTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The plugin of the embedded app, which records the input that the app hears.
    class Child final : public core::Plugin {
      public:
        explicit Child(RuntimeViewTest& owner) : test(owner) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.child");
            definition.setName("Child");
        }
        void start(core::Engine& engine) override {
            test.child = &engine;
            static_cast<void>(engine.getService<input::Input>().listen([this](const platform::Event& event) { test.heard.push_back(event); }, test.listening.getLifetime()));
        }

      private:
        RuntimeViewTest& test;
    };

    // Makes an embedded app of 320 by 180 points at 2 pixels a point, whose input the test hears in `heard`.
    [[nodiscard]] std::shared_ptr<platform::EmbeddedRuntime> create() {
        const std::string manifest = R"({"name": "Test Child", "identifier": "com.haylen.app.child"})";
        platform::EmbeddedRuntime::Options options;
        options.package = std::make_shared<io::MemoryPackage>("child", std::map<std::string, std::vector<std::uint8_t>>{{"haylen.json", std::vector<std::uint8_t>(manifest.begin(), manifest.end())}});
        options.size = {320.0F, 180.0F};
        options.density = 2.0F;
        // clang-format off
        options.createApplication = [this] {
            return std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) { set.add(std::make_unique<Child>(*this)); });
        };
        // clang-format on
        std::shared_ptr<platform::EmbeddedRuntime> runtime = getEngine().getService<platform::EmbeddedRuntimesPlugin>().create(std::move(options));
        runtime->start();
        return runtime;
    }

    [[nodiscard]] std::shared_ptr<Gui> mountView(const platform::EmbeddedRuntime& runtime, const std::string& properties) {
        return mount(R"({"kind": "column", "children": [{"kind": "runtimeView", "id": "app", "runtime": )" + std::to_string(runtime.getId()) + properties + R"(}, {"kind": "button", "id": "other", "text": "Other"}]})");
    }

    [[nodiscard]] const platform::Event* findHeard(platform::Event::Type type) const {
        const auto found = std::ranges::find_if(heard, [type](const platform::Event& event) { return event.type == type; });
        return found != heard.end() ? &*found : nullptr;
    }

    // The actions of its field that the embedded app heard since the last call.
    [[nodiscard]] std::vector<platform::TextInput::Action> takeActions() {
        std::vector<platform::TextInput::Action> actions;
        for (const platform::Event& event : heard) {
            if (event.type == platform::Event::Type::TextAction) {
                actions.push_back(event.textAction);
            }
        }

        heard.clear();
        return actions;
    }

    core::Engine* child = nullptr;
    std::vector<platform::Event> heard;
    core::LifetimeSource listening;
};

TEST_F(RuntimeViewTest, HandsThePointerInPixelsOfTheSurfaceAndTakesTheFocus) {
    const std::shared_ptr<platform::EmbeddedRuntime> runtime = create();
    const std::shared_ptr<Gui> gui = mountView(*runtime, R"(, "fit": "fill", "width": 160, "height": 90)");
    frames(2);
    const Component* view = gui->find("app");
    ASSERT_NE(view, nullptr);
    const math::Rect2D bounds = view->getBounds();
    const math::Vec2 quarter = bounds.getMin() + bounds.getSize() * 0.25F;

    pointer(platform::Event::Type::MouseMove, quarter);
    pointer(platform::Event::Type::MouseDown, quarter);
    frames(2);
    const platform::Event* down = findHeard(platform::Event::Type::MouseDown);
    ASSERT_NE(down, nullptr);
    EXPECT_NEAR(down->position.x, 160.0F, 1.0F);
    EXPECT_NEAR(down->position.y, 90.0F, 1.0F);
    EXPECT_NE(findHeard(platform::Event::Type::MouseEnter), nullptr);
    EXPECT_TRUE(runtime->isFocused());

    pointer(platform::Event::Type::MouseUp, quarter);
    key(input::Key::A);
    frames(2);
    const platform::Event* typed = findHeard(platform::Event::Type::KeyDown);
    ASSERT_NE(typed, nullptr);
    EXPECT_EQ(typed->key, input::Key::A);

    // A character that the app around the view posts types into a field of the embedded app as it does into its own.
    getEngine().postInput({.type = platform::Event::Type::Character, .character = U'b'});
    frames(2);
    const platform::Event* posted = findHeard(platform::Event::Type::Character);
    ASSERT_NE(posted, nullptr);
    EXPECT_EQ(posted->character, U'b');
    EXPECT_TRUE(posted->posted);

    wheel(quarter, 1.0F);
    frames(2);
    EXPECT_NE(findHeard(platform::Event::Type::MouseScroll), nullptr);

    click(*gui, "other");
    frames(2);
    EXPECT_FALSE(runtime->isFocused());
}

// A field of the embedded app hears the up arrow and Tab as it would alone, and only escape ends its editing, whether the platform has a native field or the app around it edits from the keys.
TEST_F(RuntimeViewTest, HandsTheFieldOfTheAppEveryActionOfTheKeys) {
    using Action = platform::TextInput::Action;
    const std::shared_ptr<platform::EmbeddedRuntime> runtime = create();
    const std::shared_ptr<Gui> gui = mountView(*runtime, R"(, "width": 160, "height": 90)");
    frames(2);
    ASSERT_NE(child, nullptr);
    child->getService<input::AppTextField>().edit({.text = "One\nTwo", .selectionStart = 5, .selectionEnd = 5, .options = {.keyboard = platform::TextInput::Keyboard::Multiline, .rowMoves = true}});
    click(*gui, "app");
    frames(2);
    const platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    ASSERT_TRUE(input.isEditing());

    getFixture().device().setNativeTextInput(true);
    static_cast<void>(takeActions());
    for (const Action action : {Action::MoveRowUp, Action::Next, Action::Previous}) {
        getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = input.getPublished().back().id}, .textAction = action});
        frames(2);
    }

    EXPECT_EQ(takeActions(), (std::vector{Action::MoveRowUp, Action::Next, Action::Previous}));
    EXPECT_TRUE(input.isEditing());

    getFixture().device().setNativeTextInput(false);
    key(input::Key::Up);
    key(input::Key::Tab);
    frames(2);
    EXPECT_EQ(takeActions(), (std::vector{Action::MoveRowUp, Action::Next}));
    EXPECT_TRUE(input.isEditing());
    key(input::Key::Escape);
    frames(2);
    EXPECT_EQ(takeActions(), std::vector{Action::Dismissed});
    EXPECT_FALSE(input.isEditing());
}

TEST_F(RuntimeViewTest, SizesTheAppToTheView) {
    const std::shared_ptr<platform::EmbeddedRuntime> runtime = create();
    const std::shared_ptr<Gui> gui = mountView(*runtime, R"(, "width": 200, "height": 100)");
    frames(2);
    const Backend& backend = getUi().getContext().getBackend();
    const float pointsPerUnit = backend.getPointsPerUnit();
    EXPECT_NEAR(runtime->getSize().x, 200.0F * pointsPerUnit, 0.01F);
    EXPECT_NEAR(runtime->getSize().y, 100.0F * pointsPerUnit, 0.01F);
    EXPECT_NEAR(runtime->getDensity(), backend.getDensity().x / pointsPerUnit, 0.01F);
}

} // namespace haylen::ui
