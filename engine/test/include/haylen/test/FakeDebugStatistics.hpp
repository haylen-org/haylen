// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `20ab3d3d8476bf3aa954c939616cb4efaba7ce69e17768c3c52e30f7b206a15f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/StatisticsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.debug.Statistics`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugStatistics final : public haylen::debug::StatisticsProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink values)> read;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void read(HaylenSink values) override {
        calls.emplace_back("read");
        if (answers.read) {
            answers.read(values);
        }
    }
};

} // namespace haylen::test
