// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `24a83d85a26d77be50ed1e9f328d4da9e63bcf7d44f4bced6c388afe8f15cd84`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LogProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Log`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreLog final : public haylen::core::LogProvider {
  public:
    struct Answers {
        std::function<void(const haylen::core::LogClient::Record& record)> write;
        std::function<void(HaylenCallback sink, const haylen::core::LogClient::SinkOptions& options)> addSink;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void write(const haylen::core::LogClient::Record& record) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(record);
        }
    }

    void addSink(HaylenCallback sink, const haylen::core::LogClient::SinkOptions& options) override {
        calls.emplace_back("addSink");
        if (answers.addSink) {
            answers.addSink(sink, options);
            return;
        }
        haylen::core::ContractCallback(sink).release();
    }
};

} // namespace haylen::test
