// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `972ee10ebc758316e6e800b8db68b144b08a9a94370e766fab349c831e21d192`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Timelines3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation3d.Timelines3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DTimelines3D final : public haylen::animation3d::Timelines3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation3d::Timelines3DClient::Options& options)> create;
        std::function<void(HaylenHandle timeline, const haylen::animation3d::Timelines3DClient::Options& options)> replace;
        std::function<haylen::animation3d::Timelines3DClient::Info(HaylenHandle timeline)> getInfo;
        std::function<HaylenInstance(HaylenHandle timeline)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle timeline)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation3d::Timelines3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void replace(HaylenHandle timeline, const haylen::animation3d::Timelines3DClient::Options& options) override {
        calls.emplace_back("replace");
        if (answers.replace) {
            answers.replace(timeline, options);
        }
    }

    [[nodiscard]] haylen::animation3d::Timelines3DClient::Info getInfo(HaylenHandle timeline) override {
        calls.emplace_back("getInfo");
        if (answers.getInfo) {
            return answers.getInfo(timeline);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle timeline) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(timeline);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle timeline) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(timeline);
        }
    }
};

} // namespace haylen::test
