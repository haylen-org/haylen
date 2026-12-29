#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppConfigClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/LogClient.hpp"
#include "haylen/test/FakeCoreAppConfig.hpp"
#include "haylen/test/FakeCoreLog.hpp"

namespace haylen::test {

// A fake records each call that reaches it through the table of the contract and answers with what the test sets.
TEST(FakesTest, RecordCallsAndAnswerWhatTheTestSets) {
    FakeCoreLog log;
    std::vector<std::string> messages;
    log.answers.write = [&messages](const core::LogClient::Record& record) { messages.emplace_back(record.message); };
    const core::LogClient client = log.getClient();
    client.write({.level = core::LogClient::Level::Info, .message = "The plugin started."});
    client.write({.level = core::LogClient::Level::Warning, .message = "The plugin waits."});

    EXPECT_EQ(log.calls, (std::vector<std::string_view>{"write", "write"}));
    EXPECT_EQ(messages, (std::vector<std::string>{"The plugin started.", "The plugin waits."}));
}

// A fake without an answer gives an empty value, and an answer that fails reaches the caller as the failure of the call.
TEST(FakesTest, AnswerEmptyValuesAndPassFailuresToTheCaller) {
    FakeCoreAppConfig config;
    EXPECT_TRUE(config.getClient().getSettings("maps").empty());

    config.answers.getSettings = [](std::string_view plugin) { return plugin == "maps" ? std::string_view(R"({"zoom": 3})") : std::string_view(); };
    EXPECT_EQ(config.getClient().getSettings("maps"), R"({"zoom": 3})");
    EXPECT_EQ(config.calls, (std::vector<std::string_view>{"getSettings", "getSettings"}));

    FakeCoreLog log;
    log.answers.write = [](const core::LogClient::Record&) { throw std::runtime_error("The log is full."); };
    EXPECT_THROW(log.getClient().write({.message = "The plugin started."}), core::ContractError);
}

} // namespace haylen::test
