// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `1b7aa1b1c2091176f5acfa42f952c17516a1604c26fdbeabaf6e97e44356f782`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/Tilesets3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.terrain3d.Tilesets3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTerrain3DTilesets3D final : public haylen::terrain3d::Tilesets3DProvider {
  public:
    struct Answers {
        std::function<haylen::terrain3d::Tilesets3DClient::Tile()> getDefaults;
        std::function<HaylenHandle(HaylenOwner owner, const haylen::terrain3d::Tilesets3DClient::Options& options)> create;
        std::function<haylen::terrain3d::Tilesets3DClient::Description(HaylenHandle tileset)> describe;
        std::function<std::int32_t(HaylenHandle tileset, const haylen::terrain3d::Tilesets3DClient::Tile& tile)> addTile;
        std::function<void(HaylenHandle tileset, std::int32_t number, const haylen::terrain3d::Tilesets3DClient::Tile& tile)> setTile;
        std::function<void(HaylenHandle tileset, HaylenHandle model, const haylen::terrain3d::Tilesets3DClient::Tile& values)> addModel;
        std::function<std::int32_t(HaylenHandle tileset, std::string_view name)> findTile;
        std::function<std::string_view(HaylenHandle tileset, std::int32_t number)> getTileName;
        std::function<HaylenInstance(HaylenHandle tileset)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle tileset)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::terrain3d::Tilesets3DClient::Tile getDefaults() noexcept override {
        calls.emplace_back("getDefaults");
        if (answers.getDefaults) {
            return answers.getDefaults();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::terrain3d::Tilesets3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] haylen::terrain3d::Tilesets3DClient::Description describe(HaylenHandle tileset) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(tileset);
        }
        return {};
    }

    [[nodiscard]] std::int32_t addTile(HaylenHandle tileset, const haylen::terrain3d::Tilesets3DClient::Tile& tile) override {
        calls.emplace_back("addTile");
        if (answers.addTile) {
            return answers.addTile(tileset, tile);
        }
        return {};
    }

    void setTile(HaylenHandle tileset, std::int32_t number, const haylen::terrain3d::Tilesets3DClient::Tile& tile) override {
        calls.emplace_back("setTile");
        if (answers.setTile) {
            answers.setTile(tileset, number, tile);
        }
    }

    void addModel(HaylenHandle tileset, HaylenHandle model, const haylen::terrain3d::Tilesets3DClient::Tile& values) override {
        calls.emplace_back("addModel");
        if (answers.addModel) {
            answers.addModel(tileset, model, values);
        }
    }

    [[nodiscard]] std::int32_t findTile(HaylenHandle tileset, std::string_view name) override {
        calls.emplace_back("findTile");
        if (answers.findTile) {
            return answers.findTile(tileset, name);
        }
        return {};
    }

    [[nodiscard]] std::string_view getTileName(HaylenHandle tileset, std::int32_t number) override {
        calls.emplace_back("getTileName");
        if (answers.getTileName) {
            return answers.getTileName(tileset, number);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle tileset) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(tileset);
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

    void release(HaylenHandle tileset) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(tileset);
        }
    }
};

} // namespace haylen::test
