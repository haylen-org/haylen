// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `fc900b0e903071edaa064e4c79c71670cdadfdb49f6d2dd54aca3f78ba88b4f3`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The client of the service `haylen.graphics2d.TileMaps2D`, which calls the table of its provider. The drawings of the Tiled maps that plugins hold through `haylen.tiled.Maps2D`, each kept until it is released or its owner ends. A drawing bakes the tiles of its map once, draws them in few calls and catches up with every change of a cell by itself, so a plugin draws a map of any size in every frame with one call.
class TileMaps2DClient final {
  public:
    // What a drawing shows.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_TILE_MAPS2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.TileMaps2D.Options";

        HaylenHandle map{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DTileMaps2DOptions toC(const Options& value) noexcept {
            HaylenGraphics2DTileMaps2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.map = value.map;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics2DTileMaps2DOptions& value) noexcept {
            Options result;
            result.map = value.map;
            result.next = value.header.next;
            return result;
        }
    };

    // What of the map draws and where.
    struct Draw {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_TILE_MAPS2D_DRAW_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.TileMaps2D.Draw";

        std::string_view mapLayer{};
        haylen::math::Vec2 position{};
        std::int32_t layer{};
        float depth{};
        bool ySort{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DTileMaps2DDraw toC(const Draw& value) noexcept {
            HaylenGraphics2DTileMaps2DDraw result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mapLayer = haylen::core::ContractValues::toC(value.mapLayer);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.layer = value.layer;
            result.depth = value.depth;
            result.ySort = value.ySort;
            return result;
        }
        [[nodiscard]] static Draw fromC(const HaylenGraphics2DTileMaps2DDraw& value) noexcept {
            Draw result;
            result.mapLayer = haylen::core::ContractValues::fromC(value.mapLayer);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.layer = value.layer;
            result.depth = value.depth;
            result.ySort = value.ySort;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics2d.TileMaps2D";

    TileMaps2DClient() = default;
    explicit TileMaps2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics2DTileMaps2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const TileMaps2DClient::Options& options) const {
        const HaylenGraphics2DTileMaps2DOptions optionsValue = TileMaps2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void update(HaylenHandle drawing, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, drawing, seconds, failure.getError());
        failure.check(code, kName, "update");
    }

    void draw(HaylenHandle drawing, const TileMaps2DClient::Draw& options) const {
        const HaylenGraphics2DTileMaps2DDraw optionsValue = TileMaps2DClient::Draw::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->draw(self, drawing, &optionsValue, failure.getError());
        failure.check(code, kName, "draw");
    }

    void release(HaylenHandle drawing) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, drawing, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenGraphics2DTileMaps2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics2d
