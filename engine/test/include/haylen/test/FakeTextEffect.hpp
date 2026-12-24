// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `6527024027bac8209fa25d0fe6733d43b796df7e9fb7635e62b0d0d861c3afe0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/EffectProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.text.Effect`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextEffect final : public haylen::text::EffectProvider {
  public:
    struct Answers {
        std::function<void(const haylen::text::EffectClient::Run& run, haylen::text::EffectParametersClient parameters)> apply;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void apply(const haylen::text::EffectClient::Run& run, haylen::text::EffectParametersClient parameters) override {
        calls.emplace_back("apply");
        if (answers.apply) {
            answers.apply(run, parameters);
        }
    }
};

} // namespace haylen::test
