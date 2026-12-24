// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `f79ccd83f2b9e45f7b2e78c55a894d545323cc7434479815ebb0e5959996a7c5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/DownloadsProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.content.Downloads`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentDownloads final : public haylen::content::DownloadsProvider {
  public:
    struct Answers {
        std::function<haylen::content::DownloadsClient::State()> getState;
        std::function<bool(std::string_view path)> isLocal;
        std::function<void(std::span<const HaylenString> paths, HaylenOwner owner, HaylenCallback finished)> prefetch;
        std::function<void(HaylenOwner owner, HaylenCallback checked)> check;
        std::function<void(HaylenOwner owner, HaylenCallback finished)> download;
        std::function<void()> apply;
        std::function<void()> cancel;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::content::DownloadsClient::State getState() override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState();
        }
        return {};
    }

    [[nodiscard]] bool isLocal(std::string_view path) override {
        calls.emplace_back("isLocal");
        if (answers.isLocal) {
            return answers.isLocal(path);
        }
        return {};
    }

    void prefetch(std::span<const HaylenString> paths, HaylenOwner owner, HaylenCallback finished) override {
        calls.emplace_back("prefetch");
        if (answers.prefetch) {
            answers.prefetch(paths, owner, finished);
            return;
        }
        haylen::core::ContractCallback(finished).release();
    }

    void check(HaylenOwner owner, HaylenCallback checked) override {
        calls.emplace_back("check");
        if (answers.check) {
            answers.check(owner, checked);
            return;
        }
        haylen::core::ContractCallback(checked).release();
    }

    void download(HaylenOwner owner, HaylenCallback finished) override {
        calls.emplace_back("download");
        if (answers.download) {
            answers.download(owner, finished);
            return;
        }
        haylen::core::ContractCallback(finished).release();
    }

    void apply() override {
        calls.emplace_back("apply");
        if (answers.apply) {
            answers.apply();
        }
    }

    void cancel() noexcept override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel();
        }
    }
};

} // namespace haylen::test
