// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `b360c736f7fa2332d9d2c86c428955a39c3660f6a69c184cb99d4ce884f334f4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/Terrains3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.terrain3d.Terrains3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTerrain3DTerrains3D final : public haylen::terrain3d::Terrains3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::terrain3d::Terrains3DClient::Options& options)> create;
        std::function<haylen::terrain3d::Terrains3DClient::Description(HaylenHandle terrain)> describe;
        std::function<void(HaylenHandle terrain, haylen::math::Vec3 position)> setPosition;
        std::function<void(HaylenHandle terrain, std::uint64_t tree, std::uint64_t node)> setOfComponent;
        std::function<HaylenHandle(std::uint64_t tree, std::uint64_t node, HaylenOwner owner)> getOfComponent;
        std::function<void(HaylenHandle material, std::uint64_t tree, std::uint64_t node)> setMaterialOfComponent;
        std::function<void(HaylenHandle terrain, const haylen::terrain3d::Terrains3DClient::Region& region, const haylen::terrain3d::Terrains3DClient::Samples& samples)> readRegion;
        std::function<void(HaylenHandle terrain, const haylen::terrain3d::Terrains3DClient::Region& region, const haylen::terrain3d::Terrains3DClient::Samples& samples, const haylen::terrain3d::Terrains3DClient::Samples& before)> writeRegion;
        std::function<haylen::terrain3d::Terrains3DClient::Region(HaylenHandle terrain, const haylen::terrain3d::Terrains3DClient::Brush& brush)> findBrushed;
        std::function<void(HaylenHandle terrain, const haylen::terrain3d::Terrains3DClient::Brush& brush)> applyBrush;
        std::function<float(HaylenHandle terrain, float x, float z)> getHeight;
        std::function<haylen::math::Vec3(HaylenHandle terrain, float x, float z)> getNormal;
        std::function<haylen::terrain3d::Terrains3DClient::Hit(HaylenHandle terrain, haylen::math::Vec3 origin, haylen::math::Vec3 direction, float maxDistance)> raycast;
        std::function<HaylenInstance(HaylenHandle terrain)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle terrain)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::terrain3d::Terrains3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] haylen::terrain3d::Terrains3DClient::Description describe(HaylenHandle terrain) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(terrain);
        }
        return {};
    }

    void setPosition(HaylenHandle terrain, haylen::math::Vec3 position) override {
        calls.emplace_back("setPosition");
        if (answers.setPosition) {
            answers.setPosition(terrain, position);
        }
    }

    void setOfComponent(HaylenHandle terrain, std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("setOfComponent");
        if (answers.setOfComponent) {
            answers.setOfComponent(terrain, tree, node);
        }
    }

    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override {
        calls.emplace_back("getOfComponent");
        if (answers.getOfComponent) {
            return answers.getOfComponent(tree, node, owner);
        }
        return {};
    }

    void setMaterialOfComponent(HaylenHandle material, std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("setMaterialOfComponent");
        if (answers.setMaterialOfComponent) {
            answers.setMaterialOfComponent(material, tree, node);
        }
    }

    void readRegion(HaylenHandle terrain, const haylen::terrain3d::Terrains3DClient::Region& region, const haylen::terrain3d::Terrains3DClient::Samples& samples) override {
        calls.emplace_back("readRegion");
        if (answers.readRegion) {
            answers.readRegion(terrain, region, samples);
        }
    }

    void writeRegion(HaylenHandle terrain, const haylen::terrain3d::Terrains3DClient::Region& region, const haylen::terrain3d::Terrains3DClient::Samples& samples, const haylen::terrain3d::Terrains3DClient::Samples& before) override {
        calls.emplace_back("writeRegion");
        if (answers.writeRegion) {
            answers.writeRegion(terrain, region, samples, before);
        }
    }

    [[nodiscard]] haylen::terrain3d::Terrains3DClient::Region findBrushed(HaylenHandle terrain, const haylen::terrain3d::Terrains3DClient::Brush& brush) override {
        calls.emplace_back("findBrushed");
        if (answers.findBrushed) {
            return answers.findBrushed(terrain, brush);
        }
        return {};
    }

    void applyBrush(HaylenHandle terrain, const haylen::terrain3d::Terrains3DClient::Brush& brush) override {
        calls.emplace_back("applyBrush");
        if (answers.applyBrush) {
            answers.applyBrush(terrain, brush);
        }
    }

    [[nodiscard]] float getHeight(HaylenHandle terrain, float x, float z) override {
        calls.emplace_back("getHeight");
        if (answers.getHeight) {
            return answers.getHeight(terrain, x, z);
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec3 getNormal(HaylenHandle terrain, float x, float z) override {
        calls.emplace_back("getNormal");
        if (answers.getNormal) {
            return answers.getNormal(terrain, x, z);
        }
        return {};
    }

    [[nodiscard]] haylen::terrain3d::Terrains3DClient::Hit raycast(HaylenHandle terrain, haylen::math::Vec3 origin, haylen::math::Vec3 direction, float maxDistance) override {
        calls.emplace_back("raycast");
        if (answers.raycast) {
            return answers.raycast(terrain, origin, direction, maxDistance);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle terrain) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(terrain);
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

    void release(HaylenHandle terrain) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(terrain);
        }
    }
};

} // namespace haylen::test
