// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `d2ae7e1b85a7cc1b79f47e0d2a596fa90f670b52359e0f90a907a51f14e43280`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/KeyProviderProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the interface `haylen.content.KeyProvider`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentKeyProvider final : public haylen::content::KeyProviderProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink ids)> getKeyIds;
        std::function<bool(std::span<const std::byte> id, varn_dataview* target)> getKey;
        std::function<void(std::span<const std::byte> id, HaylenCallback done)> requestKey;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void getKeyIds(HaylenSink ids) override {
        calls.emplace_back("getKeyIds");
        if (answers.getKeyIds) {
            answers.getKeyIds(ids);
        }
    }

    [[nodiscard]] bool getKey(std::span<const std::byte> id, varn_dataview* target) override {
        calls.emplace_back("getKey");
        if (answers.getKey) {
            return answers.getKey(id, target);
        }
        return {};
    }

    void requestKey(std::span<const std::byte> id, HaylenCallback done) override {
        calls.emplace_back("requestKey");
        if (answers.requestKey) {
            answers.requestKey(id, done);
            return;
        }
        haylen::core::ContractCallback(done).release();
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
