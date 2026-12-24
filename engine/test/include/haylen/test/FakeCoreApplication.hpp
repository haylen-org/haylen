// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `5ab3cdc6ab8af571bb0c8ab7c001b9a9a2c669dcc8935336661123c5d31d5d76`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ApplicationProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.core.Application`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreApplication final : public haylen::core::ApplicationProvider {
  public:
    struct Answers {
        std::function<void(std::span<const std::byte> entry, haylen::core::ApplicationClient::Form form, const HaylenKernel* engine)> start;
        std::function<haylen::core::ApplicationClient::Change(std::string_view path, std::span<const std::byte> source)> reload;
        std::function<void(std::string_view message)> receiveDebugMessage;
        std::function<void()> disconnectDebugger;
        std::function<bool()> isHalted;
        std::function<void()> stop;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void start(std::span<const std::byte> entry, haylen::core::ApplicationClient::Form form, const HaylenKernel* engine) override {
        calls.emplace_back("start");
        if (answers.start) {
            answers.start(entry, form, engine);
        }
    }

    [[nodiscard]] haylen::core::ApplicationClient::Change reload(std::string_view path, std::span<const std::byte> source) override {
        calls.emplace_back("reload");
        if (answers.reload) {
            return answers.reload(path, source);
        }
        return haylen::core::ApplicationProvider::reload(path, source);
    }

    void receiveDebugMessage(std::string_view message) noexcept override {
        calls.emplace_back("receiveDebugMessage");
        if (answers.receiveDebugMessage) {
            answers.receiveDebugMessage(message);
            return;
        }
        haylen::core::ApplicationProvider::receiveDebugMessage(message);
    }

    void disconnectDebugger() noexcept override {
        calls.emplace_back("disconnectDebugger");
        if (answers.disconnectDebugger) {
            answers.disconnectDebugger();
            return;
        }
        haylen::core::ApplicationProvider::disconnectDebugger();
    }

    [[nodiscard]] bool isHalted() noexcept override {
        calls.emplace_back("isHalted");
        if (answers.isHalted) {
            return answers.isHalted();
        }
        return haylen::core::ApplicationProvider::isHalted();
    }

    void stop() noexcept override {
        calls.emplace_back("stop");
        if (answers.stop) {
            answers.stop();
        }
    }
};

} // namespace haylen::test
