#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/conversation/Conversation.hpp"
#include "haylen/conversation/ConversationState.hpp"
#include "haylen/conversation/Expression.hpp"
#include "haylen/conversation/Extensions.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::conversation {

class ConversationTest : public ::testing::Test {
  protected:
    static constexpr std::string_view kFile = "dialogue/smith.conversation";

    // The functions and kinds of steps that the walks of a test reach.
    Extensions extensions;

    [[nodiscard]] static std::shared_ptr<const Conversation> read(const char* text) {
        const haylen::core::Json document = haylen::core::Json::parse(text);
        return std::make_shared<const Conversation>(Conversation::parse(haylen::core::JsonReader(document, kFile)));
    }

    // Returns the line that the conversation shows, and throws when it shows none, so a test never reads a line that is not there.
    [[nodiscard]] static const ConversationState::Line& lineOf(const ConversationState& state) {
        const std::optional<ConversationState::Line>& line = state.getLine();
        if (!line) {
            throw std::runtime_error("The conversation shows no line.");
        }

        return *line;
    }

    [[nodiscard]] static std::string refusal(const char* text) {
        try {
            const haylen::core::Json document = haylen::core::Json::parse(text);
            static_cast<void>(Conversation::parse(haylen::core::JsonReader(document, kFile)));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    // clang-format off
    static constexpr const char* kSmith = R"({
        "variables": {"gold": 30, "metSmith": false},
        "nodes": {
            "greeting": {
                "steps": [
                    {"speaker": "smith", "text": "smith.hello", "tags": ["happy"], "if": "not metSmith"},
                    {"speaker": "smith", "text": "smith.again", "if": "metSmith"},
                    {"command": "wave", "arguments": {"hand": "left"}},
                    {"set": {"metSmith": true}}
                ],
                "choices": [
                    {"text": "choice.buy", "if": "gold >= 10", "next": "buy"},
                    {"text": "choice.ask", "next": "rumor", "once": true},
                    {"text": "choice.leave"}
                ]
            },
            "buy": {
                "steps": [{"set": {"gold": "gold - 10"}}, {"command": "giveItem", "arguments": {"item": "sword"}}, {"text": "smith.thanks"}],
                "next": "greeting"
            },
            "rumor": {"steps": [{"text": ["rumor.one", "rumor.two", "rumor.three"]}], "next": "greeting"}
        }
    })";
    // clang-format on
};

class ExpressionTest : public ::testing::Test {
  protected:
    // Answers the calls of expressions that call no function.
    [[nodiscard]] static haylen::core::Json noCall(std::string_view name, std::span<const haylen::core::Json>) {
        throw std::logic_error("The expression calls \"" + std::string(name) + "\", which the test does not add.");
    }
};

TEST_F(ExpressionTest, EvaluatesWithTheTruthOfLua) {
    // clang-format off
    const auto lookup = [](std::string_view name) -> haylen::core::Json {
        if (name == "gold") {
            return 30;
        }

        if (name == "visits.greeting") {
            return 2;
        }

        return name == "title" ? haylen::core::Json("Sir") : haylen::core::Json();
    };
    // clang-format on
    EXPECT_EQ(Expression::parse("gold - 10 * 2").evaluate(lookup, noCall), 10);
    EXPECT_EQ(Expression::parse("(gold - 10) / 4").evaluate(lookup, noCall), 5.0);
    EXPECT_EQ(Expression::parse("-gold + 1").evaluate(lookup, noCall), -29);
    EXPECT_TRUE(Expression::parse("gold >= 30 and visits.greeting == 2").test(lookup, noCall));
    EXPECT_TRUE(Expression::parse("missing == nil and not missing").test(lookup, noCall));
    EXPECT_TRUE(Expression::parse("title == 'Sir' or order").test(lookup, noCall));
    EXPECT_FALSE(Expression::parse("title ~= \"Sir\"").test(lookup, noCall));
    EXPECT_TRUE(Expression::parse("0").test(lookup, noCall)) << "Zero is true, as in Lua.";
    EXPECT_EQ(Expression::parse("missing or 5").evaluate(lookup, noCall), 5);

    // clang-format off
    const auto refusal = [](const char* text) {
        try {
            static_cast<void>(Expression::parse(text));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(refusal("gold >"), "The expression \"gold >\" ends where a value belongs at character 7.");
    EXPECT_EQ(refusal("(gold"), "The expression \"(gold\" misses a closing parenthesis at character 6.");
    EXPECT_EQ(refusal("gold 5"), "The expression \"gold 5\" has text after its end at character 6.");
    EXPECT_EQ(refusal("'open"), "The expression \"'open\" has a string that is not closed at character 1.");
    EXPECT_THROW(static_cast<void>(Expression::parse("title + 1").evaluate(lookup, noCall)), std::invalid_argument);
}

// Integers keep every digit and wrap around past 64 bits, and longer whole numbers are floats, as in Lua.
TEST_F(ExpressionTest, ReadsAndComputesIntegersAsLuaDoes) {
    const Expression::Lookup lookup = [](std::string_view) { return haylen::core::Json(); };
    EXPECT_EQ(Expression::parse("9007199254740993").evaluate(lookup, noCall), 9007199254740993);
    EXPECT_EQ(Expression::parse("9223372036854775807 + 1").evaluate(lookup, noCall), std::numeric_limits<std::int64_t>::min());
    EXPECT_EQ(Expression::parse("-(0 - 9223372036854775807 - 1)").evaluate(lookup, noCall), std::numeric_limits<std::int64_t>::min());
    EXPECT_EQ(Expression::parse("4294967296 * 4294967296").evaluate(lookup, noCall), 0);
    EXPECT_EQ(Expression::parse("99999999999999999999").evaluate(lookup, noCall), 1e20);
    EXPECT_FALSE(Expression::parse("9007199254740993 == 9007199254740992").test(lookup, noCall));
    EXPECT_TRUE(Expression::parse("9007199254740993 > 9007199254740992").test(lookup, noCall));
    EXPECT_TRUE(Expression::parse("1 == 1.0").test(lookup, noCall));
}

// Reading and evaluating keep their place in lists instead of recursing, so an expression of any depth stays within the smallest native stack, the one of a Windows thread.
TEST_F(ExpressionTest, ReadsAndEvaluatesExpressionsOfAnyDepth) {
    const Expression::Lookup lookup = [](std::string_view) { return haylen::core::Json(); };
    constexpr int kLevels = 100000;
    std::string negations;
    std::string minuses;
    std::string chain = "1";
    for (int index = 0; index < kLevels; ++index) {
        negations += "not ";
        minuses += "-";
        chain += " + 1";
    }

    EXPECT_EQ(Expression::parse(std::string(kLevels, '(') + "1" + std::string(kLevels, ')')).evaluate(lookup, noCall), 1);
    EXPECT_EQ(Expression::parse(negations + "nil").evaluate(lookup, noCall), false);
    EXPECT_EQ(Expression::parse(minuses + "1").evaluate(lookup, noCall), 1);
    EXPECT_EQ(Expression::parse(chain).evaluate(lookup, noCall), kLevels + 1);
}

// Operators bind as in Lua, a comparison takes no second comparison beside it and `not` begins only a whole condition.
TEST_F(ExpressionTest, BindsOperatorsAsLuaDoes) {
    const Expression::Lookup lookup = [](std::string_view) { return haylen::core::Json(); };
    EXPECT_EQ(Expression::parse("not 1 == 2").evaluate(lookup, noCall), true);
    EXPECT_EQ(Expression::parse("not nil and false").evaluate(lookup, noCall), false);
    EXPECT_EQ(Expression::parse("2 - 3 - 4 * -2 / 4").evaluate(lookup, noCall), 1.0);
    EXPECT_EQ(Expression::parse("1 < 2 and 2 < 3 or false").evaluate(lookup, noCall), true);
    EXPECT_EQ(Expression::parse("1 < (2 < 3 and 4)").evaluate(lookup, noCall), true);
    EXPECT_EQ(Expression::parse("false and 1 + 'a' or 5").evaluate(lookup, noCall), 5);

    // clang-format off
    const auto refusal = [](std::string_view text) -> std::string {
        try {
            static_cast<void>(Expression::parse(text));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    };
    // clang-format on
    EXPECT_EQ(refusal("1 < 2 < 3"), "The expression \"1 < 2 < 3\" has text after its end at character 7.");
    EXPECT_EQ(refusal("(1 < 2 < 3)"), "The expression \"(1 < 2 < 3)\" misses a closing parenthesis at character 8.");
    EXPECT_EQ(refusal("1 < (2) < 3"), "The expression \"1 < (2) < 3\" has text after its end at character 9.");
    EXPECT_EQ(refusal("1 == not 2"), "The expression \"1 == not 2\" has \"not\" where a value belongs at character 6.");
    EXPECT_EQ(refusal("-not 2"), "The expression \"-not 2\" has \"not\" where a value belongs at character 2.");
    EXPECT_EQ(refusal("((1)"), "The expression \"((1)\" misses a closing parenthesis at character 5.");
    EXPECT_EQ(refusal("1 +"), "The expression \"1 +\" ends where a value belongs at character 4.");
}

TEST_F(ExpressionTest, CallsFunctionsWithTheValuesOfTheirArguments) {
    const Expression::Lookup lookup = [](std::string_view name) { return name == "gold" ? haylen::core::Json(30) : haylen::core::Json(); };
    // clang-format off
    const Expression::Call call = [](std::string_view name, std::span<const haylen::core::Json> arguments) {
        if (name == "inventory.count") {
            return haylen::core::Json(arguments.size() == 1 && arguments[0] == "lamp" ? 2 : 0);
        }

        return haylen::core::Json(static_cast<std::int64_t>(arguments.size()));
    };
    // clang-format on
    EXPECT_EQ(Expression::parse("inventory.count('lamp') + 1").evaluate(lookup, call), 3);
    EXPECT_EQ(Expression::parse("count() + count(1, (2), gold - 1, count(gold))").evaluate(lookup, call), 4);
    EXPECT_TRUE(Expression::parse("not (inventory.count('rope') > 0) and gold > 10").test(lookup, call));
    EXPECT_THROW(static_cast<void>(Expression::parse("missing(1)").evaluate(lookup, noCall)), std::logic_error);
    EXPECT_THROW(static_cast<void>(Expression::parse("(1, 2)")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Expression::parse("count(1,)")), std::invalid_argument);
}

TEST_F(ConversationTest, NamesTheFileAndTheKeyOfAMistake) {
    EXPECT_EQ(refusal(R"({"nodes": {}})"), "The key \"nodes\" of \"dialogue/smith.conversation\" needs at least one node by name, not {}.");
    EXPECT_EQ(refusal(R"({"nodes": {"a": {"next": "b"}}})"), "The key \"nodes.a.next\" of \"dialogue/smith.conversation\" leads to the node \"b\", which the conversation does not have.");
    EXPECT_EQ(refusal(R"({"nodes": {"a": {"steps": [{"text": "x"}, {"jump": "c"}]}}})"), "The key \"nodes.a.steps[1].jump\" of \"dialogue/smith.conversation\" leads to the node \"c\", which the conversation does not have.");
    EXPECT_EQ(refusal(R"({"nodes": {"a": {"steps": [{"text": "x", "colour": 1}]}}})"), "The key \"nodes.a.steps[0]\" of \"dialogue/smith.conversation\" has the unknown key \"colour\". It takes \"if\", \"speaker\", \"text\" or \"tags\".");
    EXPECT_EQ(refusal(R"({"nodes": {"a": {"steps": [{"wait": 1}]}}})"), "The key \"nodes.a.steps[0]\" of \"dialogue/smith.conversation\" has none of \"text\", \"command\", \"set\" and \"jump\", nor the key of a kind of step that a plugin adds, such as \"camera.shot\".");
    EXPECT_EQ(refusal(R"({"nodes": {"a": {"steps": [{"text": ["x", 2]}]}}})"), "The key \"nodes.a.steps[0].text[1]\" of \"dialogue/smith.conversation\" needs a text, not 2.");
    EXPECT_EQ(refusal(R"({"nodes": {"a": {"steps": [{"set": {"gold": [1]}}]}}})"), "The key \"nodes.a.steps[0].set.gold\" of \"dialogue/smith.conversation\" needs an expression, a number or a boolean, not [1].");
    EXPECT_EQ(refusal(R"({"nodes": {"a": {"choices": [{"text": "x", "if": "gold >"}]}}})"), "The key \"nodes.a.choices[0].if\" of \"dialogue/smith.conversation\" is an expression that cannot be read. The expression \"gold >\" ends where a value belongs at character 7.");
    EXPECT_EQ(read(kSmith)->getTexts(), (std::vector<std::string>{"smith.thanks", "smith.hello", "smith.again", "choice.buy", "choice.ask", "choice.leave", "rumor.one", "rumor.two", "rumor.three"}));
}

TEST_F(ConversationTest, WalksLinesConditionsChoicesAndCommands) {
    ConversationState state(read(kSmith), extensions, haylen::core::Json{{"gold", 15}}, 7);
    state.start("greeting");
    ASSERT_TRUE(state.getLine());
    EXPECT_EQ(lineOf(state).text, "smith.hello");
    EXPECT_EQ(lineOf(state).speaker, "smith");
    EXPECT_EQ(lineOf(state).tags, std::vector<std::string>{"happy"});

    std::vector<std::string> heard;
    state.advance();
    ASSERT_EQ(state.getChoices().size(), 3U);
    ASSERT_TRUE(state.getLine()) << "The line before the choices stays with them.";
    EXPECT_EQ(lineOf(state).text, "smith.hello");
    EXPECT_EQ(state.getVariables().at("metSmith"), true);
    state.deliverCommands();
    const haylen::core::Connection listening = state.commanded.connect([&heard](std::string_view name, const haylen::core::Json& arguments) { heard.push_back(std::string(name) + " " + arguments.dump()); });
    state.deliverCommands();
    EXPECT_EQ(heard, std::vector<std::string>{R"(wave {"hand":"left"})"}) << "Commands wait for the first listener.";
    EXPECT_THROW(state.advance(), std::logic_error);
    EXPECT_THROW(state.choose(3), std::out_of_range);

    state.choose(0);
    state.deliverCommands();
    EXPECT_EQ(lineOf(state).text, "smith.thanks");
    EXPECT_EQ(state.getVariables().at("gold"), 5);
    EXPECT_EQ(heard.back(), R"(giveItem {"item":"sword"})");
    state.advance();
    EXPECT_EQ(lineOf(state).text, "smith.again");
    EXPECT_EQ(state.getVisits("greeting"), 2);
    state.advance();
    ASSERT_EQ(state.getChoices().size(), 2U) << "The gold no longer allows buying.";
    EXPECT_EQ(state.getChoices()[0].text, "choice.ask");

    state.choose(0);
    EXPECT_EQ(lineOf(state).text.substr(0, 6), "rumor.");
    state.advance();
    state.advance();
    ASSERT_EQ(state.getChoices().size(), 1U) << "A choice taken once is gone.";
    state.choose(0);
    EXPECT_TRUE(state.isFinished());
    EXPECT_FALSE(state.getLine());
    EXPECT_THROW(state.advance(), std::logic_error);
}

TEST_F(ConversationTest, PicksTheSameVariantsForTheSameSeedAndStopsLoops) {
    const std::shared_ptr<const Conversation> rumors = read(R"({"nodes": {"a": {"steps": [{"text": ["one", "two", "three", "four"]}], "next": "a"}}})");
    // clang-format off
    const auto walk = [this, &rumors](std::uint64_t seed) {
        ConversationState state(rumors, extensions, haylen::core::Json(), seed);
        state.start("a");
        std::string picked;
        for (int index = 0; index < 12; ++index) {
            picked += lineOf(state).text + " ";
            state.advance();
        }

        return picked;
    };
    // clang-format on
    EXPECT_EQ(walk(3), walk(3));
    EXPECT_NE(walk(3), walk(4));

    ConversationState loop(read(R"({"nodes": {"a": {"steps": [{"jump": "b"}]}, "b": {"steps": [{"jump": "a"}]}}})"), extensions, haylen::core::Json(), 1);
    EXPECT_THROW(loop.start("a"), std::logic_error);
    EXPECT_THROW(loop.start("nowhere"), std::invalid_argument);
}

TEST_F(ConversationTest, StartsAgainWithoutTheChoicesAndTheLineOfTheNodeItLeft) {
    ConversationState state(read(R"({"nodes": {"ask": {"steps": [{"text": "question"}], "choices": [{"text": "yes"}, {"text": "no"}, {"text": "maybe"}]}, "pick": {"choices": [{"text": "only", "next": "ask"}]}}})"), extensions, haylen::core::Json(), 1);
    state.start("ask");
    state.advance();
    ASSERT_EQ(state.getChoices().size(), 3U);

    state.start("pick");
    EXPECT_FALSE(state.getLine());
    ASSERT_EQ(state.getChoices().size(), 1U);
    EXPECT_EQ(state.getChoices()[0].text, "only");

    state.choose(0);
    ASSERT_TRUE(state.getLine());
    EXPECT_EQ(lineOf(state).text, "question");
}

// A listener may advance the state, and the commands of the steps it runs reach the app after the ones that waited before them.
TEST_F(ConversationTest, DeliversCommandsInOrderWhenAListenerAdvances) {
    ConversationState state(read(R"({"nodes": {"a": {"steps": [{"command": "first"}, {"command": "second"}, {"text": "x"}, {"command": "third"}, {"text": "y"}]}}})"), extensions, haylen::core::Json(), 1);
    state.start("a");
    std::vector<std::string> heard;
    // clang-format off
    const haylen::core::Connection listening = state.commanded.connect([&heard, &state](std::string_view name, const haylen::core::Json&) {
        heard.emplace_back(name);

        if (name == "first") {
            state.advance();
            state.deliverCommands();
        }
    });
    // clang-format on
    state.deliverCommands();

    EXPECT_EQ(heard, (std::vector<std::string>{"first", "second", "third"}));
    EXPECT_EQ(lineOf(state).text, "y");
}

// A game that saves itself when a command arrives loses none of the commands after it.
TEST_F(ConversationTest, ASaveInsideAListenerKeepsTheCommandsThatWait) {
    const std::shared_ptr<const Conversation> forge = read(R"({"nodes": {"a": {"steps": [{"command": "first"}, {"command": "second", "arguments": {"item": "sword"}}, {"command": "third"}, {"text": "x"}]}}})");
    ConversationState state(forge, extensions, haylen::core::Json(), 1);
    state.start("a");
    haylen::core::Json saved;
    // clang-format off
    const haylen::core::Connection saving = state.commanded.connect([&saved, &state](std::string_view name, const haylen::core::Json&) {
        if (name == "first") {
            saved = state.save();
        }
    });
    // clang-format on
    state.deliverCommands();

    const std::shared_ptr<ConversationState> restored = ConversationState::restore(forge, extensions, haylen::core::Json::parse(saved.dump()));
    std::vector<std::string> heard;
    const haylen::core::Connection listening = restored->commanded.connect([&heard](std::string_view name, const haylen::core::Json& arguments) { heard.push_back(std::string(name) + " " + arguments.dump()); });
    restored->deliverCommands();
    EXPECT_EQ(heard, (std::vector<std::string>{R"(second {"item":"sword"})", "third {}"}));
}

TEST_F(ConversationTest, SavesAndRestoresWhereItStood) {
    const std::shared_ptr<const Conversation> smith = read(kSmith);
    ConversationState state(smith, extensions, haylen::core::Json(), 11);
    state.start("greeting");
    state.advance();
    state.choose(1);
    const haylen::core::Json saved = state.save();

    const std::shared_ptr<ConversationState> restored = ConversationState::restore(smith, extensions, haylen::core::Json::parse(saved.dump()));
    EXPECT_EQ(restored->save(), saved);
    EXPECT_EQ(lineOf(*restored).text, lineOf(state).text);
    state.advance();
    restored->advance();
    EXPECT_EQ(restored->getChoices().size(), state.getChoices().size());
    EXPECT_EQ(restored->getVisits("greeting"), 2);

    // clang-format off
    const auto refusal = [&](const char* key, haylen::core::Json value) -> std::string {
        haylen::core::Json broken = saved;
        broken[key] = std::move(value);
        try {
            static_cast<void>(ConversationState::restore(smith, extensions, broken));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "";
    };
    // clang-format on
    EXPECT_EQ(refusal("node", "forge"), "The key \"node\" of the saved conversation names the node \"forge\", which the conversation lacks.");
    EXPECT_EQ(refusal("choices", {99}), "The key \"choices[0]\" of the saved conversation names the choice 100, which the node \"rumor\" of the conversation lacks.");
    EXPECT_EQ(refusal("random", {"1", "2", "3", "four"}), "The key \"random[3]\" of the saved conversation needs a whole number from 0 written as a text, not \"four\".");
    EXPECT_EQ(refusal("variables", 3), "The key \"variables\" of the saved conversation needs an object, not 3.");
}

// A bag that opens beside the talk decides the choices on offer at once, while everything else of the walk stays where it was.
TEST_F(ConversationTest, AsksTheConditionsOfTheChoicesOnOfferAgain) {
    // clang-format off
    const std::shared_ptr<const Conversation> forge = read(R"json({
        "variables": {"lit": false},
        "nodes": {
            "forge": {
                "steps": [{"text": ["cold", "dark", "still"]}],
                "choices": [
                    {"text": "news", "once": true, "next": "forge"},
                    {"text": "coal", "if": "bag.count() > 0 and not lit", "next": "forge"},
                    {"text": "ashes", "if": "lit"}
                ]
            }
        }
    })json");
    // clang-format on
    haylen::core::LifetimeSource owner;
    int coal = 0;
    const haylen::core::Connection count = extensions.addFunction("bag.count", [&coal](std::span<const haylen::core::Json>) { return haylen::core::Json(coal); }, owner.getLifetime());
    // clang-format off
    const auto offered = [](const ConversationState& state) {
        std::string texts;
        for (const ConversationState::Choice& choice : state.getChoices()) {
            texts += (texts.empty() ? "" : ",") + choice.text;
        }
        return texts;
    };
    // clang-format on

    ConversationState state(forge, extensions, haylen::core::Json(), 5);
    state.start("forge");
    coal = 1;
    EXPECT_FALSE(state.refreshChoices()) << "The line shows and no choice is on offer yet.";
    state.advance();
    EXPECT_EQ(offered(state), "news,coal");
    EXPECT_FALSE(state.refreshChoices());

    coal = 0;
    haylen::core::Json expected = state.save();
    EXPECT_TRUE(state.refreshChoices());
    EXPECT_EQ(offered(state), "news");
    expected["choices"] = haylen::core::Json::array({0});
    EXPECT_EQ(state.save(), expected);

    // The news stay used up, so a walk without coal keeps its place with no choice, also over a save, until the coal is back.
    state.choose(0);
    coal = 1;
    state.advance();
    coal = 0;
    EXPECT_TRUE(state.refreshChoices());
    EXPECT_EQ(offered(state), "");
    EXPECT_FALSE(state.isFinished());
    const std::shared_ptr<ConversationState> restored = ConversationState::restore(forge, extensions, state.save());
    coal = 1;
    EXPECT_TRUE(restored->refreshChoices());
    EXPECT_EQ(offered(*restored), "coal");
    restored->setVariable("lit", true);
    EXPECT_TRUE(restored->refreshChoices());
    EXPECT_EQ(offered(*restored), "ashes");

    // A walk that goes on without a choice ends as its node says, and a condition that fails leaves the choices alone.
    coal = 0;
    state.advance();
    EXPECT_TRUE(state.isFinished());
    owner.end();
    restored->setVariable("lit", false);
    EXPECT_THROW(static_cast<void>(restored->refreshChoices()), std::invalid_argument);
    EXPECT_EQ(offered(*restored), "ashes");
}

TEST_F(ConversationTest, CallsTheFunctionsAndRunsTheKindsOfStepsThatPluginsAdd) {
    // clang-format off
    const std::shared_ptr<const Conversation> chest = read(R"json({
        "variables": {"opened": false},
        "nodes": {
            "chest": {
                "steps": [
                    {"text": "chest.locked", "if": "not inventory.has('key')"},
                    {"inventory.take": {"item": "key"}, "if": "inventory.has('key')"},
                    {"text": "chest.open", "if": "opened"}
                ]
            }
        }
    })json");
    // clang-format on
    haylen::core::LifetimeSource owner;
    bool holdsKey = true;
    const haylen::core::Connection has = extensions.addFunction("inventory.has", [&holdsKey](std::span<const haylen::core::Json> arguments) { return haylen::core::Json(holdsKey && arguments.size() == 1 && arguments[0] == "key"); }, owner.getLifetime());
    // clang-format off
    const haylen::core::Connection take = extensions.addStepType("inventory.take", [&holdsKey](const haylen::core::Json& arguments, const haylen::core::Json& variables) {
        holdsKey = arguments.at("item") != "key";
        return variables.at("opened") == false ? haylen::core::Json{{"opened", true}} : haylen::core::Json();
    }, owner.getLifetime());
    // clang-format on

    ConversationState state(chest, extensions, haylen::core::Json(), 1);
    state.start("chest");
    EXPECT_EQ(lineOf(state).text, "chest.open");
    EXPECT_FALSE(holdsKey);
    EXPECT_THROW(static_cast<void>(extensions.addFunction("inventory.has", [](std::span<const haylen::core::Json>) { return haylen::core::Json(); }, {})), std::invalid_argument);
    EXPECT_TRUE(extensions.addStepType("bag-of-tricks.take", [](const haylen::core::Json&, const haylen::core::Json&) { return haylen::core::Json(); }, owner.getLifetime()).isConnected());
    EXPECT_THROW(static_cast<void>(extensions.addStepType("take", [](const haylen::core::Json&, const haylen::core::Json&) { return haylen::core::Json(); }, {})), std::invalid_argument);

    owner.end();
    EXPECT_FALSE(has.isConnected());
    EXPECT_FALSE(take.isConnected());
    ConversationState after(chest, extensions, haylen::core::Json(), 1);
    EXPECT_THROW(after.start("chest"), std::invalid_argument);
    EXPECT_NE(refusal(R"({"nodes": {"a": {"steps": [{"take": 1}]}}})").find("nor the key of a kind of step that a plugin adds"), std::string::npos);
}

TEST_F(ConversationTest, RefusesToWalkOnFromInsideAStep) {
    ConversationState* walk = nullptr;
    // clang-format off
    const haylen::core::Connection skip = extensions.addStepType("tour.skip", [&walk](const haylen::core::Json&, const haylen::core::Json&) {
        EXPECT_THROW(walk->advance(), std::logic_error);
        return haylen::core::Json();
    }, {});
    // clang-format on
    ConversationState state(read(R"({"nodes": {"start": {"steps": [{"text": "One"}, {"tour.skip": {}}, {"text": "Two"}, {"text": "Three"}]}}})"), extensions, {}, 1);
    walk = &state;
    state.start("start");
    state.advance();
    EXPECT_EQ(lineOf(state).text, "Two");
}

TEST_F(ConversationTest, AnExtensionThatEndsFromInsideItsOwnCallFinishesTheCall) {
    const std::shared_ptr<const Conversation> gate = read(R"({"nodes": {"gate": {"steps": [{"text": "open", "if": "once.first() == 1"}, {"text": "again", "if": "once.first() == 2"}]}}})");
    haylen::core::Connection first;
    // clang-format off
    const auto answer = [this, &first, name = std::string("a name that lives as long as the function that holds it")](std::span<const haylen::core::Json>) {
        first.disconnect();
        first = extensions.addFunction("once.first", [](std::span<const haylen::core::Json>) { return haylen::core::Json(2); }, {});
        return haylen::core::Json(name.starts_with("a name") ? 1 : 0);
    };
    // clang-format on
    first = extensions.addFunction("once.first", answer, {});

    ConversationState state(gate, extensions, haylen::core::Json(), 1);
    state.start("gate");
    EXPECT_EQ(lineOf(state).text, "open");
    state.advance();
    EXPECT_EQ(lineOf(state).text, "again");
}

} // namespace haylen::conversation
