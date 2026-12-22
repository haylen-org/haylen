// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `111bbcc14689dbc61921a32459c06014284dcc6dff85a3bf79f825228c2899d6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/MemoryProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Memory`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreMemory final : public haylen::core::MemoryProvider {
  public:
    struct Answers {
        std::function<void(HaylenName category, std::int64_t bytes)> track;
        std::function<haylen::core::MemoryClient::Usage(HaylenName category)> getUsage;
        std::function<void(HaylenSink usages)> listUsages;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void track(HaylenName category, std::int64_t bytes) noexcept override {
        calls.emplace_back("track");
        if (answers.track) {
            answers.track(category, bytes);
        }
    }

    [[nodiscard]] haylen::core::MemoryClient::Usage getUsage(HaylenName category) override {
        calls.emplace_back("getUsage");
        if (answers.getUsage) {
            return answers.getUsage(category);
        }
        return {};
    }

    void listUsages(HaylenSink usages) noexcept override {
        calls.emplace_back("listUsages");
        if (answers.listUsages) {
            answers.listUsages(usages);
        }
    }
};

} // namespace haylen::test
