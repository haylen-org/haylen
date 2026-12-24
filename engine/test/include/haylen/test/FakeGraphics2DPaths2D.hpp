// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `7b924fac95c2db16df29b68e774488b20303ebb82a57d387b94414476adacb42`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Paths2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics2d.Paths2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics2DPaths2D final : public haylen::graphics2d::Paths2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics2d::Paths2DClient::Commands& options)> create;
        std::function<void(HaylenHandle path)> release;
        std::function<void(HaylenHandle path, const haylen::graphics2d::Paths2DClient::Commands& commands)> setCommands;
        std::function<void(HaylenHandle path, HaylenHandle shape, haylen::math::Rect2D area)> trace;
        std::function<haylen::math::Rect2D(HaylenHandle path)> getBounds;
        std::function<void(HaylenHandle path, float tolerance, HaylenSink outlines)> readOutlines;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics2d::Paths2DClient::Commands& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle path) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(path);
        }
    }

    void setCommands(HaylenHandle path, const haylen::graphics2d::Paths2DClient::Commands& commands) override {
        calls.emplace_back("setCommands");
        if (answers.setCommands) {
            answers.setCommands(path, commands);
        }
    }

    void trace(HaylenHandle path, HaylenHandle shape, haylen::math::Rect2D area) override {
        calls.emplace_back("trace");
        if (answers.trace) {
            answers.trace(path, shape, area);
        }
    }

    [[nodiscard]] haylen::math::Rect2D getBounds(HaylenHandle path) override {
        calls.emplace_back("getBounds");
        if (answers.getBounds) {
            return answers.getBounds(path);
        }
        return {};
    }

    void readOutlines(HaylenHandle path, float tolerance, HaylenSink outlines) override {
        calls.emplace_back("readOutlines");
        if (answers.readOutlines) {
            answers.readOutlines(path, tolerance, outlines);
        }
    }
};

} // namespace haylen::test
