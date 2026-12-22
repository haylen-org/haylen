// The command "haylen engine contract" generates this file from `engine/contract/tiled.json`, and the digest of the rest of the file is `123b9b9cfc8d48730490efddc249ce5700d1770932192e6b5c38b77cc715b364`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/tiled/Maps2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.tiled.Maps2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTiledMaps2D final : public haylen::tiled::Maps2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view path, HaylenOwner owner)> load;
        std::function<void(HaylenHandle map)> release;
        std::function<haylen::tiled::Maps2DClient::Info(HaylenHandle map)> getInfo;
        std::function<std::uint32_t(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row)> getTile;
        std::function<void(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row, std::uint32_t gid)> setTile;
        std::function<void(HaylenHandle map, std::string_view layer, HaylenSink objects)> getObjects;
        std::function<haylen::core::Variant(HaylenHandle map, std::string_view name)> getProperty;
        std::function<haylen::math::Vec2(HaylenHandle map, std::int32_t column, std::int32_t row)> cellToWorld;
        std::function<haylen::tiled::Maps2DClient::Cell(HaylenHandle map, haylen::math::Vec2 position)> worldToCell;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle load(std::string_view path, HaylenOwner owner) override {
        calls.emplace_back("load");
        if (answers.load) {
            return answers.load(path, owner);
        }
        return {};
    }

    void release(HaylenHandle map) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(map);
        }
    }

    [[nodiscard]] haylen::tiled::Maps2DClient::Info getInfo(HaylenHandle map) override {
        calls.emplace_back("getInfo");
        if (answers.getInfo) {
            return answers.getInfo(map);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row) override {
        calls.emplace_back("getTile");
        if (answers.getTile) {
            return answers.getTile(map, layer, column, row);
        }
        return {};
    }

    void setTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row, std::uint32_t gid) override {
        calls.emplace_back("setTile");
        if (answers.setTile) {
            answers.setTile(map, layer, column, row, gid);
        }
    }

    void getObjects(HaylenHandle map, std::string_view layer, HaylenSink objects) override {
        calls.emplace_back("getObjects");
        if (answers.getObjects) {
            answers.getObjects(map, layer, objects);
        }
    }

    [[nodiscard]] const haylen::core::Variant& getProperty(HaylenHandle map, std::string_view name) override {
        calls.emplace_back("getProperty");
        getPropertyResult = answers.getProperty ? answers.getProperty(map, name) : haylen::core::Variant();
        return getPropertyResult;
    }

    [[nodiscard]] haylen::math::Vec2 cellToWorld(HaylenHandle map, std::int32_t column, std::int32_t row) override {
        calls.emplace_back("cellToWorld");
        if (answers.cellToWorld) {
            return answers.cellToWorld(map, column, row);
        }
        return {};
    }

    [[nodiscard]] haylen::tiled::Maps2DClient::Cell worldToCell(HaylenHandle map, haylen::math::Vec2 position) override {
        calls.emplace_back("worldToCell");
        if (answers.worldToCell) {
            return answers.worldToCell(map, position);
        }
        return {};
    }

  private:
    haylen::core::Variant getPropertyResult;
};

} // namespace haylen::test
