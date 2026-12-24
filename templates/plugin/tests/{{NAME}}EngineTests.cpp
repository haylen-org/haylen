#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/test/FakeCoreLifetimes.hpp"
#include "haylen/test/FakeCoreLog.hpp"
#include "haylen/test/FakePlatformBridgeHandlers.hpp"
#include "haylen/test/FakePlatformNativeReplies.hpp"
#include "haylen/test/PluginHarness.hpp"

#include "../engine/{{NAME}}Engine.hpp"

namespace {{SYMBOL}}_plugin {

// Runs the engine part of the plugin through its entry with the fakes of the services that it requires, as an engine without a native part of the plugin in the language of its platform runs it, such as the desktop player.
class {{NAME}}EngineTest : public testing::Test {
  protected:
    void SetUp() override {
        lifetimes.answers.create = [](const haylen::core::LifetimesClient::Options&) { return HaylenOwner{7}; };
        // clang-format off
        handlers.answers.add = [this](std::string_view method, haylen::platform::BridgeHandlerClient handler, HaylenOwner owner) {
            methods.emplace_back(method);
            owners.push_back(owner);
            echo = handler;
            return HaylenHandle{1};
        };
        // clang-format on
        replies.answers.resolve = [this](const haylen::platform::NativeRepliesClient::Reply& reply) { answers.emplace_back(reply.value); };
        replies.answers.emit = [this](const haylen::platform::NativeRepliesClient::Event& event) { events.emplace_back(event.name); };
        log.answers.write = [this](const haylen::core::LogClient::Record& record) { lines.emplace_back(record.message); };

        harness.provide(HAYLEN_CORE_LOG_SERVICE, log.getObject());
        harness.provide(HAYLEN_CORE_LIFETIMES_SERVICE, lifetimes.getObject());
        harness.provide(HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, handlers.getObject());
        harness.provide(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, replies.getObject());
    }

    haylen::test::FakeCoreLog log;
    haylen::test::FakeCoreLifetimes lifetimes;
    haylen::test::FakePlatformBridgeHandlers handlers;
    haylen::test::FakePlatformNativeReplies replies;
    haylen::platform::BridgeHandlerClient echo;
    std::vector<std::string> methods;
    std::vector<HaylenOwner> owners;
    std::vector<std::string> answers;
    std::vector<std::string> events;
    std::vector<std::string> lines;
    haylen::test::PluginHarness harness{&haylen_plugin_{{SYMBOL}}};
};

// Without a native part of the plugin, the engine part answers the method under an owner that ends when the part stops.
TEST_F({{NAME}}EngineTest, AnswersTheEchoAndSendsItsEvent) {
    harness.start();
    ASSERT_EQ(methods, (std::vector<std::string>{"{{ID}}.echo"}));
    EXPECT_EQ(owners, (std::vector<HaylenOwner>{7}));

    echo.call({.id = 3, .method = "{{ID}}.echo", .params = R"({"message": "Hello."})"});
    EXPECT_EQ(answers, (std::vector<std::string>{R"({"message":"Hello."})"}));
    EXPECT_EQ(events, (std::vector<std::string>{"{{ID}}.echoed"}));

    harness.stop();
    EXPECT_EQ(lifetimes.calls, (std::vector<std::string_view>{"create", "end"}));
}

// The hook of the update stage writes to the log once, in the first frame of the engine.
TEST_F({{NAME}}EngineTest, WritesToTheLogInTheFirstFrame) {
    harness.start();
    harness.run("haylen.stage.update");
    harness.run("haylen.stage.update");

    EXPECT_EQ(lines, (std::vector<std::string>{"The engine part of {{TITLE}} updated the first frame of the engine."}));
}

} // namespace {{SYMBOL}}_plugin
