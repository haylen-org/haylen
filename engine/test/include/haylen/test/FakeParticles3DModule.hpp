// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `3e95d24b6b217c45156e04f434911b97374239515a5805c4f3c571a8f5caca83`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/ModuleProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.particles3d.Module`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles3DModule final : public haylen::particles3d::ModuleProvider {
  public:
    struct Answers {
        std::function<void(const haylen::particles3d::ModuleClient::Step& step)> update;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void update(const haylen::particles3d::ModuleClient::Step& step) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(step);
        }
    }
};

} // namespace haylen::test
