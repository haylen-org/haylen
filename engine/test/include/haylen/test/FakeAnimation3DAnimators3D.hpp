// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `2f2d6d44c79007db458bce2072dc3e3f03d925a4133493cf3b235e337ffd9d05`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Animators3DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation3d.Animators3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DAnimators3D final : public haylen::animation3d::Animators3DProvider {
  public:
    struct Answers {
        std::function<void(std::uint64_t tree, std::uint64_t node, HaylenHandle skeleton)> setSkeleton;
        std::function<void(std::uint64_t tree, std::uint64_t node, HaylenHandle clip)> addClip;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name)> removeClip;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view clip, const haylen::animation3d::Animators3DClient::Crossfade& options)> crossfade;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::animation::AnimatorLayer& layer)> addLayer;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name)> removeLayer;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds)> fadeLayer;
        std::function<float(std::uint64_t tree, std::uint64_t node, std::string_view name)> getLayerWeight;
        std::function<void(std::uint64_t tree, std::uint64_t node, float speed, float seconds)> fadeSpeed;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view blendNode, std::span<const HaylenString> layers)> setBlend;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 parameter)> setBlendParameter;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::core::Variant& description, const haylen::animation3d::Animators3DClient::ModifierOptions& options)> addModifier;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name)> removeModifier;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds)> fadeModifier;
        std::function<float(std::uint64_t tree, std::uint64_t node, std::string_view name)> getModifierWeight;
        std::function<void(std::uint64_t tree, std::uint64_t node, const haylen::animation3d::Animators3DClient::RootMotion& motion)> setRootMotion;
        std::function<haylen::animation3d::Animators3DClient::RootDelta(std::uint64_t tree, std::uint64_t node)> getRootDelta;
        std::function<void(std::uint64_t tree, std::uint64_t node, HaylenSink bones)> getBones;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::animation3d::Animators3DClient::PoseSpace space, varn_dataview* values)> readPose;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::animation::AnimatorEvent event, HaylenCallback heard, HaylenOwner owner)> listen;
        std::function<HaylenHandle(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, HaylenOwner owner)> makeStateGraphPlayer;
        std::function<haylen::core::SnapshotPartClient(std::uint64_t tree, std::uint64_t node, HaylenOwner owner)> makeSnapshotPart;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setSkeleton(std::uint64_t tree, std::uint64_t node, HaylenHandle skeleton) override {
        calls.emplace_back("setSkeleton");
        if (answers.setSkeleton) {
            answers.setSkeleton(tree, node, skeleton);
        }
    }

    void addClip(std::uint64_t tree, std::uint64_t node, HaylenHandle clip) override {
        calls.emplace_back("addClip");
        if (answers.addClip) {
            answers.addClip(tree, node, clip);
        }
    }

    void removeClip(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        calls.emplace_back("removeClip");
        if (answers.removeClip) {
            answers.removeClip(tree, node, name);
        }
    }

    void crossfade(std::uint64_t tree, std::uint64_t node, std::string_view clip, const haylen::animation3d::Animators3DClient::Crossfade& options) override {
        calls.emplace_back("crossfade");
        if (answers.crossfade) {
            answers.crossfade(tree, node, clip, options);
        }
    }

    void addLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::animation::AnimatorLayer& layer) override {
        calls.emplace_back("addLayer");
        if (answers.addLayer) {
            answers.addLayer(tree, node, name, layer);
        }
    }

    void removeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        calls.emplace_back("removeLayer");
        if (answers.removeLayer) {
            answers.removeLayer(tree, node, name);
        }
    }

    void fadeLayer(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) override {
        calls.emplace_back("fadeLayer");
        if (answers.fadeLayer) {
            answers.fadeLayer(tree, node, name, weight, seconds);
        }
    }

    [[nodiscard]] float getLayerWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        calls.emplace_back("getLayerWeight");
        if (answers.getLayerWeight) {
            return answers.getLayerWeight(tree, node, name);
        }
        return {};
    }

    void fadeSpeed(std::uint64_t tree, std::uint64_t node, float speed, float seconds) override {
        calls.emplace_back("fadeSpeed");
        if (answers.fadeSpeed) {
            answers.fadeSpeed(tree, node, speed, seconds);
        }
    }

    void setBlend(std::uint64_t tree, std::uint64_t node, std::string_view blendNode, std::span<const HaylenString> layers) override {
        calls.emplace_back("setBlend");
        if (answers.setBlend) {
            answers.setBlend(tree, node, blendNode, layers);
        }
    }

    void setBlendParameter(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 parameter) override {
        calls.emplace_back("setBlendParameter");
        if (answers.setBlendParameter) {
            answers.setBlendParameter(tree, node, parameter);
        }
    }

    void addModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::core::Variant& description, const haylen::animation3d::Animators3DClient::ModifierOptions& options) override {
        calls.emplace_back("addModifier");
        if (answers.addModifier) {
            answers.addModifier(tree, node, name, description, options);
        }
    }

    void removeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        calls.emplace_back("removeModifier");
        if (answers.removeModifier) {
            answers.removeModifier(tree, node, name);
        }
    }

    void fadeModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds) override {
        calls.emplace_back("fadeModifier");
        if (answers.fadeModifier) {
            answers.fadeModifier(tree, node, name, weight, seconds);
        }
    }

    [[nodiscard]] float getModifierWeight(std::uint64_t tree, std::uint64_t node, std::string_view name) override {
        calls.emplace_back("getModifierWeight");
        if (answers.getModifierWeight) {
            return answers.getModifierWeight(tree, node, name);
        }
        return {};
    }

    void setRootMotion(std::uint64_t tree, std::uint64_t node, const haylen::animation3d::Animators3DClient::RootMotion& motion) override {
        calls.emplace_back("setRootMotion");
        if (answers.setRootMotion) {
            answers.setRootMotion(tree, node, motion);
        }
    }

    [[nodiscard]] haylen::animation3d::Animators3DClient::RootDelta getRootDelta(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("getRootDelta");
        if (answers.getRootDelta) {
            return answers.getRootDelta(tree, node);
        }
        return {};
    }

    void getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) override {
        calls.emplace_back("getBones");
        if (answers.getBones) {
            answers.getBones(tree, node, bones);
        }
    }

    void readPose(std::uint64_t tree, std::uint64_t node, haylen::animation3d::Animators3DClient::PoseSpace space, varn_dataview* values) override {
        calls.emplace_back("readPose");
        if (answers.readPose) {
            answers.readPose(tree, node, space, values);
        }
    }

    void listen(std::uint64_t tree, std::uint64_t node, haylen::animation::AnimatorEvent event, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(tree, node, event, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

    [[nodiscard]] HaylenHandle makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, HaylenOwner owner) override {
        calls.emplace_back("makeStateGraphPlayer");
        if (answers.makeStateGraphPlayer) {
            return answers.makeStateGraphPlayer(tree, node, graph, owner);
        }
        return {};
    }

    [[nodiscard]] haylen::core::SnapshotPartClient makeSnapshotPart(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override {
        calls.emplace_back("makeSnapshotPart");
        if (answers.makeSnapshotPart) {
            return answers.makeSnapshotPart(tree, node, owner);
        }
        return {};
    }
};

} // namespace haylen::test
