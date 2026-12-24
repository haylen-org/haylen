#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/ReturnOverlayStyle.hpp"
#include "platform/LaunchStack.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

class LaunchStackTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::unique_ptr<DevelopmentSession> makeSession() {
        return std::make_unique<DevelopmentSession>(Player::getKernel(), Process::getCurrent().getConsoleRelay(), false);
    }

    [[nodiscard]] static core::Engine::Launch makeLaunch(bool nativeAccess, math::Color panel) {
        core::Engine::Launch request;
        request.nativeAccess = nativeAccess;
        request.returnOverlay.panel = panel;
        return request;
    }

    test::EngineFixture fixture;
    LaunchStack stack;
};

TEST_F(LaunchStackTest, KeepsWhatTheLauncherStartedWithForItsReturn) {
    std::unique_ptr<DevelopmentSession> session = makeSession();
    const DevelopmentSession* launcherSession = session.get();
    const auto launcher = std::make_shared<io::MemoryPackage>("launcher");
    stack.setArguments({"--test", "PLG-011"});
    stack.setDevelopmentSession(std::move(session));
    EXPECT_FALSE(stack.isLaunched());

    stack.push(launcher, makeLaunch(true, math::Color::fromHex(0x102030FFU)), nullptr);

    EXPECT_TRUE(stack.isLaunched());
    EXPECT_TRUE(stack.getArguments().empty());
    EXPECT_EQ(stack.getDevelopmentSession(), nullptr);
    EXPECT_TRUE(stack.hasNativeAccess());
    EXPECT_EQ(stack.getReturnOverlay().panel, math::Color::fromHex(0x102030FFU));

    const LaunchStack::Return back = stack.pop();

    EXPECT_FALSE(stack.isLaunched());
    EXPECT_EQ(back.package, launcher);
    EXPECT_EQ(back.endedSession, nullptr);
    EXPECT_EQ(std::vector<std::string>(stack.getArguments().begin(), stack.getArguments().end()), (std::vector<std::string>{"--test", "PLG-011"}));
    EXPECT_EQ(stack.getDevelopmentSession(), launcherSession);
    EXPECT_EQ(stack.getReturnOverlay().panel, ReturnOverlayStyle().panel);
}

TEST_F(LaunchStackTest, HandsBackTheSessionOfTheLaunchedAppAsItEnds) {
    stack.setDevelopmentSession(makeSession());
    const DevelopmentSession* launcherSession = stack.getDevelopmentSession();
    stack.push(std::make_shared<io::MemoryPackage>("launcher"), makeLaunch(true, ReturnOverlayStyle().panel), nullptr);
    stack.setDevelopmentSession(makeSession());
    const DevelopmentSession* launchedSession = stack.getDevelopmentSession();

    const LaunchStack::Return back = stack.pop();

    EXPECT_EQ(back.endedSession.get(), launchedSession);
    EXPECT_EQ(stack.getDevelopmentSession(), launcherSession);
}

TEST_F(LaunchStackTest, KeepsNativeAccessOnlyWhileEveryLauncherHasIt) {
    stack.push(std::make_shared<io::MemoryPackage>("first"), makeLaunch(false, ReturnOverlayStyle().panel), nullptr);
    EXPECT_FALSE(stack.hasNativeAccess());

    stack.push(std::make_shared<io::MemoryPackage>("second"), makeLaunch(true, ReturnOverlayStyle().panel), nullptr);
    EXPECT_FALSE(stack.hasNativeAccess());

    static_cast<void>(stack.pop());
    EXPECT_FALSE(stack.hasNativeAccess());

    static_cast<void>(stack.pop());
    EXPECT_TRUE(stack.hasNativeAccess());
}

TEST_F(LaunchStackTest, RestoresTheColorsOfTheHoldOnNestedReturns) {
    const auto first = std::make_shared<io::MemoryPackage>("first");
    const auto second = std::make_shared<io::MemoryPackage>("second");
    stack.push(first, makeLaunch(true, math::Color::fromHex(0x111111FFU)), nullptr);
    stack.push(second, makeLaunch(true, math::Color::fromHex(0x222222FFU)), nullptr);
    EXPECT_EQ(stack.getReturnOverlay().panel, math::Color::fromHex(0x222222FFU));

    EXPECT_EQ(stack.pop().package, second);
    EXPECT_TRUE(stack.isLaunched());
    EXPECT_EQ(stack.getReturnOverlay().panel, math::Color::fromHex(0x111111FFU));

    EXPECT_EQ(stack.pop().package, first);
    EXPECT_EQ(stack.getReturnOverlay().panel, ReturnOverlayStyle().panel);
}

TEST_F(LaunchStackTest, RefusesAReturnWhenNoAppLaunchedTheAppThatPlays) {
    EXPECT_THROW(static_cast<void>(stack.pop()), std::logic_error);
}

} // namespace haylen::platform
