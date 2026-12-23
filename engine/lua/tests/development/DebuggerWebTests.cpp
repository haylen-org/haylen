#include <gtest/gtest.h>

#include <string>

#include "development/DebuggerTest.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::lua::development {

class DebuggerWebTest : public DebuggerTest {
  protected:
    DebuggerWebTest() : DebuggerTest(false) {}
};

// A web page cannot halt, so it keeps the log points and says why the other breakpoints never take effect.
TEST_F(DebuggerWebTest, KeepsOnlyTheLogPointsOnAPageThatCannotHalt) {
    client.connect(fixture.lua());
    EXPECT_TRUE(client.getResponse(1).at("body").at("exceptionBreakpointFilters").empty());
    const int set = client.request("setBreakpoints", breakpoints({{{"line", 14}}, {{"line", 16}, {"logMessage", "sum {sum}"}}}));
    const int pause = client.request("pause");
    client.getDebugger().update(fixture.lua());
    const haylen::core::Json results = client.getResponse(set).at("body").at("breakpoints");
    EXPECT_EQ(results.at(0).at("verified"), false);
    EXPECT_NE(results.at(0).at("message").get<std::string>().find("cannot halt"), std::string::npos);
    EXPECT_EQ(results.at(1).at("verified"), true);
    EXPECT_FALSE(client.getResponse(pause).at("success").get<bool>());

    EXPECT_EQ(run(fixture.lua(), "require('mod').loop()"), "");
    EXPECT_TRUE(client.getEvents("stopped").empty());
    ASSERT_FALSE(client.getEvents("output").empty());
    EXPECT_EQ(client.getEvents("output").back().at("output"), "sum 21\n");
    EXPECT_EQ(client.getEvents("output").back().at("source").at("path"), "source/mod.lua");
    EXPECT_EQ(client.getEvents("output").back().at("line"), 16);
}

// The app runs on after an error, so its stack is gone when the editor asks, and the debugger answers from what it kept.
TEST_F(DebuggerWebTest, ShowsTheStackAndTheValuesOfAnErrorAfterItUnwound) {
    client.connect(fixture.lua());
    client.request("setExceptionBreakpoints", {{"filters", {"uncaught"}}});
    EXPECT_EQ(run(fixture.lua(), "caught = pcall(require('mod').fail, 1)"), "");
    EXPECT_FALSE(client.getResponse(client.request("stackTrace")).at("success").get<bool>());

    EXPECT_NE(run(fixture.lua(), "require('mod').fail(21)").find("broken 42"), std::string::npos);
    EXPECT_EQ(run(fixture.lua(), "collectgarbage()"), "");

    EXPECT_NE(client.getResponse(client.request("exceptionInfo")).at("body").at("description").get<std::string>().find("broken 42"), std::string::npos);
    const haylen::core::Json frames = client.getResponse(client.request("stackTrace")).at("body").at("stackFrames");
    ASSERT_GE(frames.size(), 2U);
    EXPECT_EQ(frames.at(1).at("name"), "fail");
    EXPECT_EQ(frames.at(1).at("line"), 20);

    const haylen::core::Json scopes = client.getResponse(client.request("scopes", {{"frameId", 2}})).at("body").at("scopes");
    const haylen::core::Json locals = client.getResponse(client.request("variables", {{"variablesReference", scopes.at(0).at("variablesReference")}})).at("body").at("variables");
    ASSERT_EQ(locals.size(), 2U);
    EXPECT_EQ(locals.at(0).at("value"), "21");
    EXPECT_EQ(locals.at(1).at("name"), "doubled");
    EXPECT_EQ(locals.at(1).at("value"), "42");

    const haylen::core::Json value = client.getResponse(client.request("evaluate", {{"expression", "{sum = doubled + value}"}, {"frameId", 2}})).at("body");
    const haylen::core::Json fields = client.getResponse(client.request("variables", {{"variablesReference", value.at("variablesReference")}})).at("body").at("variables");
    ASSERT_EQ(fields.size(), 1U);
    EXPECT_EQ(fields.at(0).at("name"), "sum");
    EXPECT_EQ(fields.at(0).at("value"), "63");
}

} // namespace haylen::lua::development
