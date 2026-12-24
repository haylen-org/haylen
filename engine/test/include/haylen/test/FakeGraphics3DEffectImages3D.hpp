// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `55e26ace86e8b3d993e3711b6d1f653160b49c186a106d332fa77c954fcef305`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/EffectImages3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics3d.EffectImages3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DEffectImages3D final : public haylen::graphics3d::EffectImages3DProvider {
  public:
    struct Answers {
        std::function<haylen::graphics3d::EffectImages3DClient::Image(std::string_view name, const haylen::graphics3d::EffectImages3DClient::Shape& shape)> get;
        std::function<haylen::graphics3d::EffectImages3DClient::Turns(std::string_view name, const haylen::graphics3d::EffectImages3DClient::Shape& shape)> getTurns;
        std::function<haylen::graphics3d::EffectImages3DClient::Image(std::string_view name, const haylen::graphics3d::EffectImages3DClient::Shape& shape)> getLast;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics3d::EffectImages3DClient::Image get(std::string_view name, const haylen::graphics3d::EffectImages3DClient::Shape& shape) override {
        calls.emplace_back("get");
        if (answers.get) {
            return answers.get(name, shape);
        }
        return {};
    }

    [[nodiscard]] haylen::graphics3d::EffectImages3DClient::Turns getTurns(std::string_view name, const haylen::graphics3d::EffectImages3DClient::Shape& shape) override {
        calls.emplace_back("getTurns");
        if (answers.getTurns) {
            return answers.getTurns(name, shape);
        }
        return {};
    }

    [[nodiscard]] haylen::graphics3d::EffectImages3DClient::Image getLast(std::string_view name, const haylen::graphics3d::EffectImages3DClient::Shape& shape) override {
        calls.emplace_back("getLast");
        if (answers.getLast) {
            return answers.getLast(name, shape);
        }
        return {};
    }
};

} // namespace haylen::test
