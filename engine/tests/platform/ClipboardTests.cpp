#include <gtest/gtest.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/platform/ClipboardClient.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/ContractClipboard.hpp"

namespace haylen::platform {

class ClipboardTest : public ::testing::Test {
  protected:
    // A clipboard that keeps its text, and whose reads the person refuses once the test says so, as a browser asks before a page reads.
    struct Pasteboard {
        std::string text;
        bool refusesReads = false;

        [[nodiscard]] ClipboardService::Functions describe() {
            // clang-format off
            return {
                .write = [this](std::string_view value, const std::function<void(SystemAnswer answer)>& callback) { text = value; callback({.state = SystemAnswer::State::Granted}); },
                .text = [this] { return text; },
                .read = [this](const std::function<void(SystemAnswer answer, std::string value)>& callback) {
                    if (refusesReads) {
                        callback({.state = SystemAnswer::State::Denied, .missing = {{.kind = "permission", .name = "clipboard-read", .file = {}, .snippet = {}}}, .message = "The person has not allowed the app to read the clipboard."}, {});
                        return;
                    }

                    callback({.state = SystemAnswer::State::Granted}, text);
                }};
            // clang-format on
        }
    };
};

TEST_F(ClipboardTest, WritesAndReadsTheTextThroughTheContract) {
    Pasteboard pasteboard;
    ClipboardService service(pasteboard.describe());
    const ClipboardClient client = service.getClient();
    std::optional<SystemAnswer> written;
    std::optional<std::pair<SystemAnswer, std::string>> read;

    client.setText("Island seed: 184467", ContractAnswers::make([&written](SystemAnswer value) { written = std::move(value); }));
    client.readText(ContractClipboard::make([&read](SystemAnswer answer, std::string text) { read.emplace(std::move(answer), std::move(text)); }));

    ASSERT_TRUE(written);
    EXPECT_EQ(written->state, SystemAnswer::State::Granted);
    EXPECT_EQ(client.getText(), "Island seed: 184467");
    ASSERT_TRUE(read);
    EXPECT_EQ(read->first.state, SystemAnswer::State::Granted);
    EXPECT_EQ(read->second, "Island seed: 184467");
}

// A refused read carries its state, the requirement that the app lacks and the sentence that says why.
TEST_F(ClipboardTest, CarriesARefusedReadWithWhatTheAppLacks) {
    Pasteboard pasteboard{.text = "Secret", .refusesReads = true};
    ClipboardService service(pasteboard.describe());
    const ClipboardClient client = service.getClient();
    std::optional<std::pair<SystemAnswer, std::string>> read;

    client.readText(ContractClipboard::make([&read](SystemAnswer answer, std::string text) { read.emplace(std::move(answer), std::move(text)); }));

    ASSERT_TRUE(read);
    EXPECT_EQ(read->first.state, SystemAnswer::State::Denied);
    ASSERT_EQ(read->first.missing.size(), 1U);
    EXPECT_EQ(read->first.missing.front().name, "clipboard-read");
    EXPECT_EQ(read->first.message, "The person has not allowed the app to read the clipboard.");
    EXPECT_TRUE(read->second.empty());
}

// A platform without a clipboard reads as empty.
TEST_F(ClipboardTest, ReadsAsEmptyOnAPlatformWithoutAClipboard) {
    const ClipboardClient client;

    EXPECT_FALSE(client.isPresent());
    EXPECT_TRUE(client.getText().empty());
}

} // namespace haylen::platform
