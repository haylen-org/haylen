// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `02a40ba6957b4b783a3ce54d961bbef683edae9849c29c7fa7cc622019eb6f42`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/PackSourceProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the interface `haylen.content.PackSource`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentPackSource final : public haylen::content::PackSourceProvider {
  public:
    struct Answers {
        std::function<void(std::string_view pack, HaylenCallback events)> acquire;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void acquire(std::string_view pack, HaylenCallback events) override {
        calls.emplace_back("acquire");
        if (answers.acquire) {
            answers.acquire(pack, events);
            return;
        }
        haylen::core::ContractCallback(events).release();
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
