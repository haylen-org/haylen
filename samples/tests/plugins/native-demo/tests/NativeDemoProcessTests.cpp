#include <gtest/gtest.h>

#include <cstdint>

#include "haylen/test/FakePlatformNativeReplies.hpp"
#include "haylen/test/PluginHarness.hpp"

#include "../engine/NativeDemoProcess.hpp"

namespace native_demo_plugin {

// Runs the process part of the plugin through its entry, as the kernel of a process starts it before its first app.
class NativeDemoProcessTest : public testing::Test {
  protected:
    // Starts the part with the native replies of a platform, through which its screen ends.
    void start(haylen::test::PluginHarness& harness) {
        harness.provide(haylen::platform::NativeRepliesClient::kName, replies.getObject());
        harness.start();
    }

    static std::uint32_t countStart(const haylen::test::PluginHarness& harness) {
        const HaylenObject engines = harness.findProvision(NativeDemoProcess::kEngines);
        return static_cast<const NativeDemoProcess::EnginesTable*>(engines.table)->countStart(engines.self);
    }

  private:
    haylen::test::FakePlatformNativeReplies replies;
};

// Every engine that starts in the process takes the next number, which the engine part reports to the app.
TEST_F(NativeDemoProcessTest, CountsTheEnginesThatStartInTheProcess) {
    haylen::test::PluginHarness harness{&haylen_plugin_native_demo_process};
    start(harness);

    EXPECT_EQ(countStart(harness), 1U);
    EXPECT_EQ(countStart(harness), 2U);
}

// A process that starts again counts from its first engine.
TEST_F(NativeDemoProcessTest, CountsFromTheFirstEngineOfEachProcess) {
    haylen::test::PluginHarness first{&haylen_plugin_native_demo_process};
    start(first);
    countStart(first);
    first.stop();

    haylen::test::PluginHarness second{&haylen_plugin_native_demo_process};
    start(second);
    EXPECT_EQ(countStart(second), 1U);
}

} // namespace native_demo_plugin
