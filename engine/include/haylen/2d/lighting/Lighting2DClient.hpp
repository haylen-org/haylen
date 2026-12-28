// The command "haylen engine contract" generates this file from `engine/contract/lighting2d.json`, and the digest of the rest of the file is `81f7b0a91f8666a07c85c11e79b748e10090b784f71c9590f74549e79a4c0655`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLighting2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lighting2d {

// The client of the service `haylen.lighting2d.Lighting2D`, which calls the table of its provider. The light of the nodes of the 2D trees, for the rules of a game that ask how bright a place is, such as a guard that sees only what is lit or a plant that grows in the light.
class Lighting2DClient final {
  public:
    // What asks for the light at a point.
    struct Query {
        static constexpr std::uint64_t kType = HAYLEN_LIGHTING2D_LIGHTING2D_QUERY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.lighting2d.Lighting2D.Query";

        haylen::math::Color ambient{0.0F, 0.0F, 0.0F, 0.0F};
        std::uint32_t lightMask{};
        std::int32_t layer{};
        bool shadows{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenLighting2DLighting2DQuery toC(const Query& value) noexcept {
            HaylenLighting2DLighting2DQuery result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.ambient = haylen::core::ContractValues::toC(value.ambient);
            result.lightMask = value.lightMask;
            result.layer = value.layer;
            result.shadows = value.shadows;
            return result;
        }
        [[nodiscard]] static Query fromC(const HaylenLighting2DLighting2DQuery& value) noexcept {
            Query result;
            result.ambient = haylen::core::ContractValues::fromC(value.ambient);
            result.lightMask = value.lightMask;
            result.layer = value.layer;
            result.shadows = value.shadows;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.lighting2d.Lighting2D";

    Lighting2DClient() = default;
    explicit Lighting2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenLighting2DLighting2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] haylen::math::Color illuminate(std::uint64_t tree, haylen::math::Vec2 point, const Lighting2DClient::Query& query) const {
        const HaylenLighting2DLighting2DQuery queryValue = Lighting2DClient::Query::toC(query);
        HaylenColor result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->illuminate(self, tree, haylen::core::ContractValues::toC(point), &queryValue, &result, failure.getError());
        failure.check(code, kName, "illuminate");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenLighting2DLighting2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lighting2d
