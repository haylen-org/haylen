// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `72738550299f2ad445c51144506d7affe13ff770d9458df3f6ecc00bb2920e46`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/SnapshotPartProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.core.SnapshotPart`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreSnapshotPart final : public haylen::core::SnapshotPartProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(std::uint64_t step)> save;
        std::function<void(std::uint64_t step)> restore;
        std::function<void(std::uint64_t before)> discard;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t save(std::uint64_t step) override {
        calls.emplace_back("save");
        if (answers.save) {
            return answers.save(step);
        }
        return {};
    }

    void restore(std::uint64_t step) override {
        calls.emplace_back("restore");
        if (answers.restore) {
            answers.restore(step);
        }
    }

    void discard(std::uint64_t before) noexcept override {
        calls.emplace_back("discard");
        if (answers.discard) {
            answers.discard(before);
        }
    }
};

} // namespace haylen::test
