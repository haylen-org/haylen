#include <gtest/gtest.h>

#include <cstdint>

#include "haylen/test/PluginHarness.hpp"

#include "../engine/NativeDemoProcess.hpp"

namespace native_demo {

// Runs the process part of the plugin through its entry, as the kernel of a process starts it before its first app.
class NativeDemoProcessTest : public testing::Test {
  protected:
    static std::uint32_t countStart(const haylen::test::PluginHarness& harness) {
        const HaylenObject engines = harness.findProvision(NativeDemoProcess::kEngines);
        return static_cast<const NativeDemoProcess::EnginesTable*>(engines.table)->countStart(engines.self);
    }
};

// Every engine that starts in the process takes the next number, which the engine part reports to the app.
TEST_F(NativeDemoProcessTest, CountsTheEnginesThatStartInTheProcess) {
    haylen::test::PluginHarness harness{&haylen_plugin_native_demo_process};
    harness.start();

    EXPECT_EQ(countStart(harness), 1U);
    EXPECT_EQ(countStart(harness), 2U);
}

// A process that starts again counts from its first engine.
TEST_F(NativeDemoProcessTest, CountsFromTheFirstEngineOfEachProcess) {
    haylen::test::PluginHarness first{&haylen_plugin_native_demo_process};
    first.start();
    countStart(first);
    first.stop();

    haylen::test::PluginHarness second{&haylen_plugin_native_demo_process};
    second.start();
    EXPECT_EQ(countStart(second), 1U);
}

} // namespace native_demo
