// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `fc5cc7daac6f6da66b8d3c7357130599a776ac70ef614b455e9436e7855fa17b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/RenderWorlds3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.RenderWorlds3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DRenderWorlds3D final : public haylen::graphics3d::RenderWorlds3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics3d::RenderWorlds3DClient::WorldOptions& options)> create;
        std::function<HaylenHandle(std::uint64_t tree, HaylenOwner owner)> getOfTree;
        std::function<haylen::graphics3d::RenderWorlds3DClient::Options()> getDefaults;
        std::function<haylen::graphics3d::RenderWorlds3DClient::Light()> getDefaultLight;
        std::function<HaylenHandle(HaylenHandle world, HaylenHandle mesh, const haylen::math::Mat4& transform, const haylen::graphics3d::RenderWorlds3DClient::Options& options, HaylenOwner owner)> addMesh;
        std::function<HaylenHandle(HaylenHandle world, HaylenHandle model, const haylen::math::Mat4& transform, const haylen::graphics3d::RenderWorlds3DClient::Options& options, HaylenOwner owner)> addModel;
        std::function<void(HaylenHandle instance, const haylen::graphics3d::RenderWorlds3DClient::Options& options)> setOptions;
        std::function<void(std::span<const HaylenHandle> instances, varn_dataview* values)> setTransforms;
        std::function<void(std::span<const HaylenHandle> instances, varn_dataview* values)> writeTransforms;
        std::function<void(HaylenHandle instance, const haylen::math::Mat4& transform)> teleport;
        std::function<void(HaylenHandle instance)> show;
        std::function<void(HaylenHandle instance)> hide;
        std::function<void(HaylenHandle instance, HaylenHandle mesh)> setMesh;
        std::function<void(HaylenHandle instance, varn_dataview* rows)> setPalette;
        std::function<void(HaylenHandle instance, std::span<const float> weights)> setMorphWeights;
        std::function<void(HaylenHandle instance, varn_dataview* matrices, const haylen::graphics3d::RenderWorlds3DClient::Copies& copies)> setCopies;
        std::function<void(HaylenHandle instance)> clearCopies;
        std::function<void(HaylenHandle instance)> remove;
        std::function<HaylenHandle(HaylenHandle world, const haylen::graphics3d::RenderWorlds3DClient::Light& light, HaylenOwner owner)> addLight;
        std::function<void(HaylenHandle light, const haylen::graphics3d::RenderWorlds3DClient::Light& value)> setLight;
        std::function<void(HaylenHandle light)> removeLight;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner)> holdLoading;
        std::function<void(HaylenHandle hold)> releaseLoading;
        std::function<haylen::graphics3d::RenderWorlds3DClient::LightSample(HaylenHandle world, haylen::math::Vec3 point, haylen::math::Vec3 normal, std::uint32_t layers, varn_dataview* harmonics)> sampleLightProbes;
        std::function<HaylenInstance(HaylenHandle world)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle world)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics3d::RenderWorlds3DClient::WorldOptions& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getOfTree(std::uint64_t tree, HaylenOwner owner) override {
        calls.emplace_back("getOfTree");
        if (answers.getOfTree) {
            return answers.getOfTree(tree, owner);
        }
        return {};
    }

    [[nodiscard]] haylen::graphics3d::RenderWorlds3DClient::Options getDefaults() noexcept override {
        calls.emplace_back("getDefaults");
        if (answers.getDefaults) {
            return answers.getDefaults();
        }
        return {};
    }

    [[nodiscard]] haylen::graphics3d::RenderWorlds3DClient::Light getDefaultLight() noexcept override {
        calls.emplace_back("getDefaultLight");
        if (answers.getDefaultLight) {
            return answers.getDefaultLight();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addMesh(HaylenHandle world, HaylenHandle mesh, const haylen::math::Mat4& transform, const haylen::graphics3d::RenderWorlds3DClient::Options& options, HaylenOwner owner) override {
        calls.emplace_back("addMesh");
        if (answers.addMesh) {
            return answers.addMesh(world, mesh, transform, options, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addModel(HaylenHandle world, HaylenHandle model, const haylen::math::Mat4& transform, const haylen::graphics3d::RenderWorlds3DClient::Options& options, HaylenOwner owner) override {
        calls.emplace_back("addModel");
        if (answers.addModel) {
            return answers.addModel(world, model, transform, options, owner);
        }
        return {};
    }

    void setOptions(HaylenHandle instance, const haylen::graphics3d::RenderWorlds3DClient::Options& options) override {
        calls.emplace_back("setOptions");
        if (answers.setOptions) {
            answers.setOptions(instance, options);
        }
    }

    void setTransforms(std::span<const HaylenHandle> instances, varn_dataview* values) override {
        calls.emplace_back("setTransforms");
        if (answers.setTransforms) {
            answers.setTransforms(instances, values);
        }
    }

    void writeTransforms(std::span<const HaylenHandle> instances, varn_dataview* values) override {
        calls.emplace_back("writeTransforms");
        if (answers.writeTransforms) {
            answers.writeTransforms(instances, values);
        }
    }

    void teleport(HaylenHandle instance, const haylen::math::Mat4& transform) override {
        calls.emplace_back("teleport");
        if (answers.teleport) {
            answers.teleport(instance, transform);
        }
    }

    void show(HaylenHandle instance) override {
        calls.emplace_back("show");
        if (answers.show) {
            answers.show(instance);
        }
    }

    void hide(HaylenHandle instance) override {
        calls.emplace_back("hide");
        if (answers.hide) {
            answers.hide(instance);
        }
    }

    void setMesh(HaylenHandle instance, HaylenHandle mesh) override {
        calls.emplace_back("setMesh");
        if (answers.setMesh) {
            answers.setMesh(instance, mesh);
        }
    }

    void setPalette(HaylenHandle instance, varn_dataview* rows) override {
        calls.emplace_back("setPalette");
        if (answers.setPalette) {
            answers.setPalette(instance, rows);
        }
    }

    void setMorphWeights(HaylenHandle instance, std::span<const float> weights) override {
        calls.emplace_back("setMorphWeights");
        if (answers.setMorphWeights) {
            answers.setMorphWeights(instance, weights);
        }
    }

    void setCopies(HaylenHandle instance, varn_dataview* matrices, const haylen::graphics3d::RenderWorlds3DClient::Copies& copies) override {
        calls.emplace_back("setCopies");
        if (answers.setCopies) {
            answers.setCopies(instance, matrices, copies);
        }
    }

    void clearCopies(HaylenHandle instance) override {
        calls.emplace_back("clearCopies");
        if (answers.clearCopies) {
            answers.clearCopies(instance);
        }
    }

    void remove(HaylenHandle instance) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(instance);
        }
    }

    [[nodiscard]] HaylenHandle addLight(HaylenHandle world, const haylen::graphics3d::RenderWorlds3DClient::Light& light, HaylenOwner owner) override {
        calls.emplace_back("addLight");
        if (answers.addLight) {
            return answers.addLight(world, light, owner);
        }
        return {};
    }

    void setLight(HaylenHandle light, const haylen::graphics3d::RenderWorlds3DClient::Light& value) override {
        calls.emplace_back("setLight");
        if (answers.setLight) {
            answers.setLight(light, value);
        }
    }

    void removeLight(HaylenHandle light) override {
        calls.emplace_back("removeLight");
        if (answers.removeLight) {
            answers.removeLight(light);
        }
    }

    [[nodiscard]] HaylenHandle holdLoading(HaylenHandle world, HaylenOwner owner) override {
        calls.emplace_back("holdLoading");
        if (answers.holdLoading) {
            return answers.holdLoading(world, owner);
        }
        return {};
    }

    void releaseLoading(HaylenHandle hold) override {
        calls.emplace_back("releaseLoading");
        if (answers.releaseLoading) {
            answers.releaseLoading(hold);
        }
    }

    [[nodiscard]] haylen::graphics3d::RenderWorlds3DClient::LightSample sampleLightProbes(HaylenHandle world, haylen::math::Vec3 point, haylen::math::Vec3 normal, std::uint32_t layers, varn_dataview* harmonics) override {
        calls.emplace_back("sampleLightProbes");
        if (answers.sampleLightProbes) {
            return answers.sampleLightProbes(world, point, normal, layers, harmonics);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(world);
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

    void release(HaylenHandle world) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(world);
        }
    }
};

} // namespace haylen::test
