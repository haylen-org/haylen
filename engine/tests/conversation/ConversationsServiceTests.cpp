#include <gtest/gtest.h>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/ConversationsClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::conversation {

// Plugins of every language walk through conversations by their handles through `haylen.conversation.Conversations`.
class ConversationsServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        conversations = fixture.engine().getClient<ConversationsClient>();
        lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    }

    // The texts of the choices that a walk offers, joined by commas.
    [[nodiscard]] std::string choicesOf(HaylenHandle walk) const {
        std::string texts;
        conversations.getChoices(walk, HaylenSink{.write = &ConversationsServiceTest::collectChoice, .user = &texts});
        return texts;
    }

    // The names of the commands that a walk ran since the last call, each with the hand or the item of its arguments.
    [[nodiscard]] std::string commandsOf(HaylenHandle walk) const {
        std::string texts;
        conversations.takeCommands(walk, HaylenSink{.write = &ConversationsServiceTest::collectCommand, .user = &texts});
        return texts;
    }

    // The result that a call fails with, or `HAYLEN_RESULT_OK` for a call that worked.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    static void collectChoice(void* user, const void* item) {
        const ConversationsClient::Choice choice = ConversationsClient::Choice::fromC(*static_cast<const HaylenConversationConversationsChoice*>(item));
        auto& texts = *static_cast<std::string*>(user);
        texts += (texts.empty() ? "" : ",") + std::string(choice.text);
    }

    static void collectCommand(void* user, const void* item) {
        const ConversationsClient::Command command = ConversationsClient::Command::fromC(*static_cast<const HaylenConversationConversationsCommand*>(item));
        auto& texts = *static_cast<std::string*>(user);
        texts += (texts.empty() ? "" : ",") + std::string(command.name) + " " + command.arguments.getValues()[0].getString();
    }

    // clang-format off
    static constexpr std::string_view kSmith = R"({
        "variables": {"gold": 30},
        "nodes": {
            "greeting": {
                "steps": [{"speaker": "smith", "text": "smith.hello", "tags": ["happy"]}, {"command": "wave", "arguments": {"hand": "left"}}],
                "choices": [{"text": "choice.buy", "if": "gold >= 10", "next": "buy"}, {"text": "choice.leave"}]
            },
            "buy": {"steps": [{"set": {"gold": "gold - 10"}}, {"command": "giveItem", "arguments": {"item": "sword"}}, {"text": "smith.thanks"}]}
        }
    })";
    // clang-format on

    test::EngineFixture fixture;
    ConversationsClient conversations;
    core::LifetimesClient lifetimes;
};

TEST_F(ConversationsServiceTest, WalksThroughAConversationWithItsLinesChoicesVariablesAndCommands) {
    const HaylenHandle walk = conversations.create(kSmith, "greeting", 0, {.variables = core::Variant(), .seed = 7, .next = nullptr});
    const ConversationsClient::Line line = conversations.getLine(walk);
    EXPECT_EQ(line.speaker, "smith");
    EXPECT_EQ(line.text, "smith.hello");
    ASSERT_EQ(line.tags.size(), 1U);
    EXPECT_EQ(core::ContractValues::fromC(line.tags[0]), "happy");

    // The last line stays while its choices show.
    EXPECT_EQ(choicesOf(walk), "");
    conversations.advance(walk);
    EXPECT_EQ(conversations.getLine(walk).text, "smith.hello");
    EXPECT_EQ(choicesOf(walk), "choice.buy,choice.leave");
    EXPECT_EQ(commandsOf(walk), "wave left");
    EXPECT_EQ(commandsOf(walk), "");
    EXPECT_EQ(resultOf([&] { conversations.advance(walk); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { conversations.choose(walk, 2); }), HAYLEN_RESULT_INVALID);

    conversations.choose(walk, 0);
    EXPECT_EQ(conversations.getLine(walk).text, "smith.thanks");
    EXPECT_EQ(conversations.getVariable(walk, "gold").getInteger(), 20);
    EXPECT_EQ(commandsOf(walk), "giveItem sword");

    // A saved walk comes back where it stood.
    const std::string saved(conversations.save(walk));
    const HaylenHandle restored = conversations.restore(kSmith, saved, 0);
    EXPECT_EQ(conversations.getLine(restored).text, "smith.thanks");
    EXPECT_EQ(conversations.getVariable(restored, "gold").getInteger(), 20);

    EXPECT_EQ(conversations.getNodeName(walk), "buy");
    EXPECT_EQ(conversations.getVisits(walk, "greeting"), 1);
    EXPECT_EQ(conversations.getVisits(walk, "nowhere"), 0);
    conversations.advance(walk);
    EXPECT_TRUE(conversations.isFinished(walk));
    conversations.release(walk);
    EXPECT_EQ(resultOf([&] { static_cast<void>(conversations.isFinished(walk)); }), HAYLEN_RESULT_STALE);
}

TEST_F(ConversationsServiceTest, StartsWithTheVariablesOfThePluginAndEndsWithItsOwner) {
    const HaylenOwner owner = lifetimes.create({});
    const core::Variant variables = core::Variant::fromMap({{"gold", core::Variant::fromInteger(5)}});
    const HaylenHandle walk = conversations.create(kSmith, "greeting", owner, {.variables = variables, .seed = 7, .next = nullptr});
    conversations.advance(walk);
    EXPECT_EQ(choicesOf(walk), "choice.leave");

    conversations.setVariable(walk, "gold", core::Variant::fromInteger(50));
    EXPECT_EQ(conversations.getVariable(walk, "gold").getInteger(), 50);
    EXPECT_TRUE(conversations.getVariable(walk, "silver").isNil());

    // The choices on offer follow the variable once the plugin asks for them again.
    EXPECT_EQ(choicesOf(walk), "choice.leave");
    EXPECT_TRUE(conversations.refreshChoices(walk));
    EXPECT_EQ(choicesOf(walk), "choice.buy,choice.leave");
    EXPECT_FALSE(conversations.refreshChoices(walk));

    lifetimes.end(owner);
    EXPECT_EQ(resultOf([&] { static_cast<void>(conversations.getLine(walk)); }), HAYLEN_RESULT_STALE);
}

// A walk that meets a function that nobody adds says which one, also when it goes on from a line.
TEST_F(ConversationsServiceTest, SaysWhyAWalkCannotGoOn) {
    constexpr std::string_view kDocument = R"json({"nodes": {"start": {"steps": [{"text": "hello"}, {"text": "done", "if": "quests.done()"}]}}})json";
    const HaylenHandle walk = conversations.create(kDocument, "start", 0, {.variables = core::Variant(), .seed = 0, .next = nullptr});
    try {
        conversations.advance(walk);
        FAIL() << "The walk went on without the function.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_NE(std::string(error.what()).find("quests.done"), std::string::npos) << error.what();
    }
}

TEST_F(ConversationsServiceTest, RefusesADocumentThatIsNoConversationAndANodeItLacks) {
    const ConversationsClient::Options options{.variables = core::Variant(), .seed = 0, .next = nullptr};
    EXPECT_EQ(resultOf([&] { static_cast<void>(conversations.create("{", "greeting", 0, options)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(conversations.create(kSmith, "farewell", 0, options)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(conversations.restore(kSmith, "{}", 0)); }), HAYLEN_RESULT_INVALID);
}

} // namespace haylen::conversation
