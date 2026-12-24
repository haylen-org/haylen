// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `ef72b90b821180ed76a013420f786a85167e17450ce6ed3bc7a5428a4a3fe622`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/Animators2DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation2d.Animators2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation2DAnimators2D final : public haylen::animation2d::Animators2DProvider {
  public:
    struct Answers {
        std::function<void(std::uint64_t tree, std::uint64_t node, HaylenHandle skeleton)> setSkeleton;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::animation::AnimatorLayer& layer)> addLayer;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name)> removeLayer;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds)> fadeLayer;
        std::function<float(std::uint64_t tree, std::uint64_t node, std::string_view name)> getLayerWeight;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view blendNode, std::span<const HaylenString> layers)> setBlend;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 parameter)> setBlendParameter;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::core::Variant& description, const haylen::animation2d::Animators2DClient::ModifierOptions& options)> addModifier;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name)> removeModifier;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view name, float weight, float seconds)> fadeModifier;
        std::function<float(std::uint64_t tree, std::uint64_t node, std::string_view name)> getModifierWeight;
        std::function<void(std::uint64_t tree, std::uint64_t node, HaylenSink bones)> getBones;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::animation2d::Animators2DClient::PoseSpace space, varn_dataview* values)> readPose;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::animation::AnimatorEvent event, HaylenCallback heard, HaylenOwner owner)> listen;
        std::function<HaylenHandle(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, std::string_view layer, HaylenOwner owner)> makeStateGraphPlayer;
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

    void addModifier(std::uint64_t tree, std::uint64_t node, std::string_view name, const haylen::core::Variant& description, const haylen::animation2d::Animators2DClient::ModifierOptions& options) override {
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

    void getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) override {
        calls.emplace_back("getBones");
        if (answers.getBones) {
            answers.getBones(tree, node, bones);
        }
    }

    void readPose(std::uint64_t tree, std::uint64_t node, haylen::animation2d::Animators2DClient::PoseSpace space, varn_dataview* values) override {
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

    [[nodiscard]] HaylenHandle makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, std::string_view layer, HaylenOwner owner) override {
        calls.emplace_back("makeStateGraphPlayer");
        if (answers.makeStateGraphPlayer) {
            return answers.makeStateGraphPlayer(tree, node, graph, layer, owner);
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
