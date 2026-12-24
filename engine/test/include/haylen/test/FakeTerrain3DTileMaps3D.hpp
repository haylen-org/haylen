// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `de84ec2c2f84a8d0006ca7cf3f858e8ba4184ff7a4183234f40baecf2f09b42a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/TileMaps3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.terrain3d.TileMaps3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTerrain3DTileMaps3D final : public haylen::terrain3d::TileMaps3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::terrain3d::TileMaps3DClient::Options& options)> create;
        std::function<void(HaylenHandle map, std::uint64_t tree, std::uint64_t node)> setOfComponent;
        std::function<HaylenHandle(std::uint64_t tree, std::uint64_t node, HaylenOwner owner)> getOfComponent;
        std::function<haylen::terrain3d::TileMaps3DClient::Description(HaylenHandle map)> describe;
        std::function<HaylenHandle(HaylenHandle map, HaylenOwner owner)> getTileset;
        std::function<haylen::terrain3d::TileMaps3DClient::Hit(HaylenHandle map, haylen::math::Vec3 origin, haylen::math::Vec3 direction, float maxDistance)> raycast;
        std::function<void(HaylenHandle map, const haylen::terrain3d::TileMaps3DClient::Region& region, const haylen::terrain3d::TileMaps3DClient::Cells& cells)> readCells;
        std::function<void(HaylenHandle map, const haylen::terrain3d::TileMaps3DClient::Region& region, const haylen::terrain3d::TileMaps3DClient::Cells& cells)> writeCells;
        std::function<HaylenInstance(HaylenHandle map)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle map)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::terrain3d::TileMaps3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void setOfComponent(HaylenHandle map, std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("setOfComponent");
        if (answers.setOfComponent) {
            answers.setOfComponent(map, tree, node);
        }
    }

    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override {
        calls.emplace_back("getOfComponent");
        if (answers.getOfComponent) {
            return answers.getOfComponent(tree, node, owner);
        }
        return {};
    }

    [[nodiscard]] haylen::terrain3d::TileMaps3DClient::Description describe(HaylenHandle map) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(map);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getTileset(HaylenHandle map, HaylenOwner owner) override {
        calls.emplace_back("getTileset");
        if (answers.getTileset) {
            return answers.getTileset(map, owner);
        }
        return {};
    }

    [[nodiscard]] haylen::terrain3d::TileMaps3DClient::Hit raycast(HaylenHandle map, haylen::math::Vec3 origin, haylen::math::Vec3 direction, float maxDistance) override {
        calls.emplace_back("raycast");
        if (answers.raycast) {
            return answers.raycast(map, origin, direction, maxDistance);
        }
        return {};
    }

    void readCells(HaylenHandle map, const haylen::terrain3d::TileMaps3DClient::Region& region, const haylen::terrain3d::TileMaps3DClient::Cells& cells) override {
        calls.emplace_back("readCells");
        if (answers.readCells) {
            answers.readCells(map, region, cells);
        }
    }

    void writeCells(HaylenHandle map, const haylen::terrain3d::TileMaps3DClient::Region& region, const haylen::terrain3d::TileMaps3DClient::Cells& cells) override {
        calls.emplace_back("writeCells");
        if (answers.writeCells) {
            answers.writeCells(map, region, cells);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(map);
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

    void release(HaylenHandle map) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(map);
        }
    }
};

} // namespace haylen::test
