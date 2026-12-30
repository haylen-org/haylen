// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `32ec0f76003b9b57a7328c9f9cf08a2a5beca552b61d86fe7c0d65fafb0a966a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/SoundOcclusions2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.SoundOcclusions2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DSoundOcclusions2D final : public haylen::physics2d::SoundOcclusions2DProvider {
  public:
    struct Answers {
        std::function<haylen::physics2d::SoundOcclusions2DClient::Options()> getDefaultOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::SoundOcclusions2DClient::Options& options)> add;
        std::function<void(HaylenHandle occlusion, const haylen::physics2d::SoundOcclusions2DClient::Options& options)> configure;
        std::function<void(HaylenHandle occlusion, HaylenHandle voice)> addVoice;
        std::function<void(HaylenHandle occlusion, HaylenHandle voice)> removeVoice;
        std::function<float(HaylenHandle occlusion, HaylenHandle voice)> getBlocked;
        std::function<void(HaylenHandle occlusion)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics2d::SoundOcclusions2DClient::Options getDefaultOptions() noexcept override {
        calls.emplace_back("getDefaultOptions");
        if (answers.getDefaultOptions) {
            return answers.getDefaultOptions();
        }
        return {};
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::SoundOcclusions2DClient::Options& options) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(world, owner, options);
        }
        return {};
    }

    void configure(HaylenHandle occlusion, const haylen::physics2d::SoundOcclusions2DClient::Options& options) override {
        calls.emplace_back("configure");
        if (answers.configure) {
            answers.configure(occlusion, options);
        }
    }

    void addVoice(HaylenHandle occlusion, HaylenHandle voice) override {
        calls.emplace_back("addVoice");
        if (answers.addVoice) {
            answers.addVoice(occlusion, voice);
        }
    }

    void removeVoice(HaylenHandle occlusion, HaylenHandle voice) override {
        calls.emplace_back("removeVoice");
        if (answers.removeVoice) {
            answers.removeVoice(occlusion, voice);
        }
    }

    [[nodiscard]] float getBlocked(HaylenHandle occlusion, HaylenHandle voice) override {
        calls.emplace_back("getBlocked");
        if (answers.getBlocked) {
            return answers.getBlocked(occlusion, voice);
        }
        return {};
    }

    void remove(HaylenHandle occlusion) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(occlusion);
        }
    }
};

} // namespace haylen::test
