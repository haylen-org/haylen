// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `47a595940f86eec23810b9d768758d21a4e9bd50ed87735e4cecf7ee45049b9c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/SoundOcclusions3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.SoundOcclusions3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DSoundOcclusions3D final : public haylen::physics3d::SoundOcclusions3DProvider {
  public:
    struct Answers {
        std::function<haylen::physics3d::SoundOcclusions3DClient::Options()> getDefaultOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::SoundOcclusions3DClient::Options& options)> add;
        std::function<void(HaylenHandle occlusion, const haylen::physics3d::SoundOcclusions3DClient::Options& options)> configure;
        std::function<void(HaylenHandle occlusion, HaylenHandle voice)> addVoice;
        std::function<void(HaylenHandle occlusion, HaylenHandle voice)> removeVoice;
        std::function<float(HaylenHandle occlusion, HaylenHandle voice)> getBlocked;
        std::function<void(HaylenHandle occlusion)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics3d::SoundOcclusions3DClient::Options getDefaultOptions() noexcept override {
        calls.emplace_back("getDefaultOptions");
        if (answers.getDefaultOptions) {
            return answers.getDefaultOptions();
        }
        return {};
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::SoundOcclusions3DClient::Options& options) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(world, owner, options);
        }
        return {};
    }

    void configure(HaylenHandle occlusion, const haylen::physics3d::SoundOcclusions3DClient::Options& options) override {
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
