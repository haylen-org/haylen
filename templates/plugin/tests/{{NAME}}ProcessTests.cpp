#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/test/FakeCoreLog.hpp"
#include "haylen/test/PluginHarness.hpp"

#include "../engine/{{NAME}}Process.hpp"

namespace {{SYMBOL}}_plugin {

// Runs the process part of the plugin through its entry with the fake of the log that the kernel of the process provides.
class {{NAME}}ProcessTest : public testing::Test {
  protected:
    void SetUp() override {
        log.answers.write = [this](const haylen::core::LogClient::Record& record) { lines.emplace_back(record.message); };
        harness.provide(HAYLEN_CORE_LOG_SERVICE, log.getObject());
    }

    haylen::test::FakeCoreLog log;
    std::vector<std::string> lines;
    haylen::test::PluginHarness harness{&haylen_plugin_{{SYMBOL}}_process};
};

// The process part writes to the log once as the process starts it.
TEST_F({{NAME}}ProcessTest, WritesToTheLogAsTheProcessStartsIt) {
    harness.start();
    harness.stop();

    EXPECT_EQ(lines, (std::vector<std::string>{"The process part of {{TITLE}} started once for the process."}));
}

} // namespace {{SYMBOL}}_plugin
