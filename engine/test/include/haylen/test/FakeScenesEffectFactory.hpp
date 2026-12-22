// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `f65e5c7ef236e39fe0159c2a8d8c3427c7e3821d93fc5663dbc300c9b8d34435`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/EffectFactoryProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.scenes.EffectFactory`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesEffectFactory final : public haylen::scenes::EffectFactoryProvider {
  public:
    struct Answers {
        std::function<haylen::scenes::TransitionClient(const haylen::scenes::ScenesClient::EffectOptions& options)> make;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::scenes::TransitionClient make(const haylen::scenes::ScenesClient::EffectOptions& options) override {
        calls.emplace_back("make");
        if (answers.make) {
            return answers.make(options);
        }
        return {};
    }
};

} // namespace haylen::test
