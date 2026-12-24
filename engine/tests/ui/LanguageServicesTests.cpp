#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/LanguageProvider.hpp"
#include "haylen/ui/LanguageProviderClient.hpp"
#include "haylen/ui/LanguageProviderProvider.hpp"
#include "haylen/ui/LanguageProviders.hpp"
#include "haylen/ui/LanguageProvidersClient.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/Owners.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class LanguageServicesTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A provider of the test that answers what its fields hold, in the call or, while `deferred` is set, once the test answers the suggestions it keeps.
    class Provider final : public LanguageProvider {
      public:
        std::vector<Suggestion> suggestions;
        std::optional<Hover> hint;
        std::vector<Action> actions;
        std::vector<Edit> formatting;
        std::vector<Diagnostic> diagnostics;
        bool deferred = false;
        std::vector<std::pair<std::uint64_t, Answer<std::vector<Suggestion>>>> waiting;
        std::vector<std::uint64_t> cancelled;
        std::vector<Request> suggested;
        std::optional<Request> signatureRequest;

        [[nodiscard]] bool offers(Service) const override {
            return true;
        }
        [[nodiscard]] Triggers getTriggers() const override {
            return {.suggestions = U".", .signature = U"("};
        }

        void suggest(const Request& request, Answer<std::vector<Suggestion>> answer) override {
            suggested.push_back(request);
            if (deferred) {
                waiting.emplace_back(request.id, std::move(answer));
                return;
            }

            answer(suggestions);
        }
        void hover(const Request&, Answer<std::optional<Hover>> answer) override {
            answer(hint);
        }
        void signature(const Request& request, Answer<std::optional<Signature>> answer) override {
            signatureRequest = request;
            answer(Signature{.label = "print(value, more)", .parameters = {"value", "more"}, .active = 1});
        }
        void findActions(const Request&, Answer<std::vector<Action>> answer) override {
            answer(actions);
        }
        void format(const Request&, Answer<std::vector<Edit>> answer) override {
            answer(formatting);
        }
        void diagnose(const Request&, Answer<std::vector<Diagnostic>> answer) override {
            answer(diagnostics);
        }
        void cancel(std::uint64_t id) override {
            cancelled.push_back(id);
        }
    };

    // A provider of a plugin that offers suggestions through the plugin contract, which keeps the callback of each request until the test answers it.
    class Plugin final : public LanguageProviderProvider {
      public:
        std::vector<std::pair<std::uint64_t, std::string>> requests;
        std::vector<core::ContractCallback> waiting;
        std::vector<std::uint64_t> cancelled;

        void suggest(const LanguageProviderClient::Request& request, HaylenCallback done) override {
            requests.emplace_back(request.id, std::string(request.text));
            waiting.emplace_back(done);
        }
        void hover(const LanguageProviderClient::Request&, HaylenCallback) override {}
        void signature(const LanguageProviderClient::Request&, HaylenCallback) override {}
        void findActions(const LanguageProviderClient::Request&, HaylenCallback) override {}
        void format(const LanguageProviderClient::Request&, HaylenCallback) override {}
        void diagnose(const LanguageProviderClient::Request&, HaylenCallback) override {}
        void cancel(std::uint64_t id) override {
            cancelled.push_back(id);
        }

        // Answers the request that waits at the index with one suggestion of a function.
        void answer(std::size_t index, std::string_view label) {
            const std::array suggestions{LanguageProviderClient::Suggestion::toC({.label = label, .kind = LanguageProviderClient::SuggestionKind::Function})};
            const HaylenUiLanguageProviderSuggestionsAnswer answered = LanguageProviderClient::SuggestionsAnswer::toC({.suggestions = suggestions});
            waiting[index].invoke(answered.header);
        }
    };

    LanguageServicesTest() {
        provider->suggestions = {{.label = "print", .kind = LanguageProvider::SuggestionKind::Function, .detail = "(value)"}, {.label = "pairs", .kind = LanguageProvider::SuggestionKind::Function}, {.label = "require", .kind = LanguageProvider::SuggestionKind::Function}};
        providerConnection = getUi().getLanguageProviders().add("lua", provider, lifetimes.getLifetime());
    }

    std::shared_ptr<Gui> mountEditor(std::string_view value) {
        const core::Json editor{{"kind", "codeEditor"}, {"id", "editor"}, {"document", "main.lua"}, {"value", value}, {"width", 600}, {"height", 400}};
        std::shared_ptr<Gui> gui = mount(core::Json{{"kind", "column"}, {"children", core::Json::array({editor})}}.dump());
        frames(2);
        return gui;
    }

    void run(Gui& gui, std::string_view name) {
        gui.command(getUi().getContext(), "editor", name, core::Json::object());
        frames(2);
    }

    [[nodiscard]] std::string getValue(const Gui& gui) {
        const std::optional<core::Json> properties = gui.getProperties("editor");
        EXPECT_TRUE(properties.has_value());
        return properties ? properties->at("value").get<std::string>() : std::string();
    }

    [[nodiscard]] bool isDrawn(std::string_view content) {
        try {
            static_cast<void>(findDrawnText(getUi(), content));
            return true;
        } catch (const std::exception&) {
            return false;
        }
    }

    std::shared_ptr<Provider> provider = std::make_shared<Provider>();
    core::LifetimeSource lifetimes;
    core::Connection providerConnection;
};

// The first characters of a word ask for the suggestions that complete it, the list ranks those that hold the characters in order, and the keys choose one, which replaces the word as one step of undo.
TEST_F(LanguageServicesTest, SuggestsTheWordsThatCompleteWhatIsTyped) {
    auto gui = mountEditor("");
    run(*gui, "focus");
    type(U"pr");
    frames(2);
    ASSERT_TRUE(isDrawn("print"));
    ASSERT_TRUE(isDrawn("pairs"));
    EXPECT_FALSE(isDrawn("require"));
    EXPECT_LT(findDrawnText(getUi(), "print").origin.y, findDrawnText(getUi(), "pairs").origin.y);
    EXPECT_EQ(provider->suggested.size(), 1U);

    key(input::Key::Down);
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(getValue(*gui), "pairs");
    EXPECT_FALSE(isDrawn("print"));

    run(*gui, "undo");
    EXPECT_EQ(getValue(*gui), "pr");
}

// Escape closes the list and keeps the editing, and a click on a row accepts it.
TEST_F(LanguageServicesTest, ClosesTheListAndAcceptsARowThatIsPressed) {
    auto gui = mountEditor("");
    run(*gui, "focus");
    type(U"p");
    frames(2);
    ASSERT_TRUE(isDrawn("print"));

    key(input::Key::Escape);
    frames(2);
    EXPECT_FALSE(isDrawn("print"));
    type(U"a");
    EXPECT_EQ(getValue(*gui), "pa");

    run(*gui, "suggest");
    ASSERT_TRUE(isDrawn("pairs"));
    const math::Vec2 row = findDrawnText(getUi(), "pairs").origin;
    click({row.x + 8.0F, row.y + 6.0F});
    frames(2);
    EXPECT_EQ(getValue(*gui), "pairs");
}

// An edit cancels the request it left behind and drops its answer, so only the answer for the text that shows reaches the list.
TEST_F(LanguageServicesTest, DropsTheAnswerOfARequestThatAnEditLeftBehind) {
    provider->deferred = true;
    auto gui = mountEditor("");
    run(*gui, "focus");
    type(U"p");
    ASSERT_EQ(provider->waiting.size(), 1U);
    type(U"r");
    ASSERT_EQ(provider->waiting.size(), 2U);
    EXPECT_NE(std::ranges::find(provider->cancelled, provider->waiting[0].first), provider->cancelled.end());
    EXPECT_GT(provider->suggested[1].revision, provider->suggested[0].revision);

    provider->waiting[0].second({{.label = "prompt"}});
    provider->waiting[1].second({{.label = "print"}});
    frames(2);
    EXPECT_FALSE(isDrawn("prompt"));
    EXPECT_TRUE(isDrawn("print"));
}

// The diagnostics come after a pause in the edits, show their messages, mark their lines and fill the property, and the editor reports how many of each severity it holds.
TEST_F(LanguageServicesTest, ShowsTheDiagnosticsAfterAPause) {
    provider->diagnostics = {{.line = 1, .from = 7, .to = 11, .severity = LanguageProvider::Severity::Warning, .message = "Unused value."}};
    auto gui = mountEditor("local value = 1");
    frames(30);
    EXPECT_TRUE(isDrawn("Unused value."));
    EXPECT_EQ(findLastEvent("diagnostics").value.at("warnings"), 1);
    const core::Json expected = core::Json::array({{{"line", 1}, {"from", 7}, {"to", 11}, {"severity", "warning"}, {"message", "Unused value."}}});
    EXPECT_EQ(gui->getProperties("editor")->at("diagnostics"), expected);
    EXPECT_THROW(gui->set("editor", {{"diagnostics", core::Json::array()}}), std::invalid_argument);

    provider->diagnostics.clear();
    run(*gui, "focus");
    type(U"x");
    frames(3);
    EXPECT_TRUE(isDrawn("Unused value."));
    frames(30);
    EXPECT_FALSE(isDrawn("Unused value."));
    EXPECT_EQ(findLastEvent("diagnostics").value.at("warnings"), 0);
}

// Formatting applies the edits of the provider as one step of undo, and a code action applies the edits of the action the person chooses from the list.
TEST_F(LanguageServicesTest, FormatsAndAppliesCodeActions) {
    provider->formatting = {{.from = {1, 2}, .to = {1, 2}, .text = " "}, {.from = {1, 3}, .to = {1, 3}, .text = " "}};
    provider->actions = {{.title = "Make it local", .edits = {{.from = {1, 1}, .to = {1, 1}, .text = "local "}}}};
    auto gui = mountEditor("x=1");
    run(*gui, "focus");
    run(*gui, "format");
    EXPECT_EQ(getValue(*gui), "x = 1");
    run(*gui, "undo");
    EXPECT_EQ(getValue(*gui), "x=1");

    run(*gui, "codeActions");
    ASSERT_TRUE(isDrawn("Make it local"));
    key(input::Key::Enter);
    frames(2);
    EXPECT_EQ(getValue(*gui), "local x=1");
}

// A pointer that rests over a word asks for its hint, which shows in a card until the pointer leaves the word.
TEST_F(LanguageServicesTest, ShowsTheHintOfTheWordUnderThePointer) {
    provider->hint = LanguageProvider::Hover{.text = "A number."};
    auto gui = mountEditor("local value = 1");
    const math::Vec2 line = findDrawnText(getUi(), "local value = 1").origin;
    pointer(platform::Event::Type::MouseMove, {line.x + 70.0F, line.y + 6.0F});
    frames(40);
    EXPECT_TRUE(isDrawn("A number."));

    pointer(platform::Event::Type::MouseMove, {line.x + 70.0F, line.y + 300.0F});
    frames(2 + getTransitionFrames());
    EXPECT_FALSE(isDrawn("A number."));
}

// The trigger of a signature asks for the signature of the call, which shows until the call closes.
TEST_F(LanguageServicesTest, ShowsTheSignatureOfTheCall) {
    auto gui = mountEditor("");
    run(*gui, "focus");
    type(U"f(");
    frames(2);
    ASSERT_TRUE(isDrawn("print(value, more)"));
    ASSERT_TRUE(provider->signatureRequest.has_value());
    EXPECT_EQ(provider->signatureRequest->trigger, U'(');
    EXPECT_EQ(provider->signatureRequest->position, (LanguageProvider::Position{1, 3}));

    type(U")");
    frames(2 + getTransitionFrames());
    EXPECT_FALSE(isDrawn("print(value, more)"));
}

// While the list shows, the native field of the platform hears that the keys choose, and the actions it sends move through the list and accept a row.
TEST_F(LanguageServicesTest, ChoosesThroughTheNativeField) {
    getFixture().device().setNativeTextInput(true);
    auto gui = mountEditor("");
    run(*gui, "focus");
    platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    ASSERT_TRUE(input.isEditing());
    ASSERT_FALSE(input.getPublished().empty());
    EXPECT_FALSE(input.getPublished().back().options.choosing);

    const platform::TextInput::Field published = input.getPublished().back();
    getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = published.id, .revision = published.revision, .text = "p", .selectionStart = 1, .selectionEnd = 1}});
    frames(3);
    ASSERT_TRUE(isDrawn("pairs"));
    EXPECT_TRUE(input.getPublished().back().options.choosing);

    for (const platform::TextInput::Action action : {platform::TextInput::Action::NextChoice, platform::TextInput::Action::Choose}) {
        getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = published.id}, .textAction = action});
        frames(2);
    }

    EXPECT_EQ(getValue(*gui), "pairs");
    EXPECT_FALSE(input.getPublished().back().options.choosing);
}

// The provider added last for a language answers, and the one before answers again once it ends.
TEST_F(LanguageServicesTest, AsksTheProviderAddedLast) {
    auto other = std::make_shared<Provider>();
    other->suggestions = {{.label = "pcall"}};
    core::Connection added = getUi().getLanguageProviders().add("lua", other, lifetimes.getLifetime());
    auto gui = mountEditor("");
    run(*gui, "focus");
    type(U"p");
    frames(2);
    EXPECT_TRUE(isDrawn("pcall"));
    EXPECT_TRUE(provider->suggested.empty());

    added.disconnect();
    frames(2);
    run(*gui, "suggest");
    EXPECT_TRUE(isDrawn("print"));
    EXPECT_THROW(getUi().getLanguageProviders().add("", provider, lifetimes.getLifetime()), std::invalid_argument);
}

// A provider of a plugin answers through the registry of the plugin contract in a later frame, hears the cancel of a request that an edit left behind, and the registry refuses a provider that offers nothing.
TEST_F(LanguageServicesTest, AnswersThroughThePluginContract) {
    const auto providers = getEngine().getClient<LanguageProvidersClient>();
    Plugin plugin;
    const std::array services{static_cast<std::uint32_t>(LanguageProviderClient::Service::Suggestions)};
    const HaylenHandle handle = providers.add("lua", plugin.getClient(), {.services = services, .suggestionTriggers = ".", .cancels = true}, test::Owners::make(getEngine()));
    auto gui = mountEditor("");
    run(*gui, "focus");
    type(U"p");
    type(U"r");
    ASSERT_EQ(plugin.requests.size(), 2U);
    EXPECT_EQ(plugin.requests[1].second, "pr");
    EXPECT_NE(std::ranges::find(plugin.cancelled, plugin.requests[0].first), plugin.cancelled.end());

    plugin.answer(0, "prompt");
    plugin.answer(1, "print");
    frames(2);
    EXPECT_FALSE(isDrawn("prompt"));
    EXPECT_TRUE(isDrawn("print"));
    EXPECT_TRUE(provider->suggested.empty());

    EXPECT_THROW(providers.add("lua", plugin.getClient(), {}, test::Owners::make(getEngine())), core::ContractError);
    providers.remove(handle);
}

} // namespace haylen::ui
