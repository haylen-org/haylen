// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `14267332cdeb31be04ea606dfc8d32485755d164933e8c772dec31b8b9846ab2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ProfilerProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Profiler`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreProfiler final : public haylen::core::ProfilerProvider {
  public:
    struct Answers {
        std::function<void(std::string_view name)> beginZone;
        std::function<void()> endZone;
        std::function<void(HaylenCallback sink, const haylen::core::ProfilerClient::SinkOptions& options)> addSink;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void beginZone(std::string_view name) override {
        calls.emplace_back("beginZone");
        if (answers.beginZone) {
            answers.beginZone(name);
        }
    }

    void endZone() override {
        calls.emplace_back("endZone");
        if (answers.endZone) {
            answers.endZone();
        }
    }

    void addSink(HaylenCallback sink, const haylen::core::ProfilerClient::SinkOptions& options) override {
        calls.emplace_back("addSink");
        if (answers.addSink) {
            answers.addSink(sink, options);
            return;
        }
        haylen::core::ContractCallback(sink).release();
    }
};

} // namespace haylen::test
