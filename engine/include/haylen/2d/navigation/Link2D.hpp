// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `13a428893f1988c528797648c4e736232211439335d652351ccd45a370ce2469`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/navigation/LinkKind2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// A link between two points of a mesh that an agent crosses by its kind, such as a jump over a river.
struct Link2D {
    static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_LINK2D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.navigation2d.Link2D";

    haylen::math::Vec2 from{};
    haylen::math::Vec2 to{};
    float radius{};
    bool bidirectional{};
    LinkKind2D kind{};
    std::string_view area{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation2DLink2D toC(const Link2D& value) noexcept {
        HaylenNavigation2DLink2D result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.from = haylen::core::ContractValues::toC(value.from);
        result.to = haylen::core::ContractValues::toC(value.to);
        result.radius = value.radius;
        result.bidirectional = value.bidirectional;
        result.kind = static_cast<std::uint32_t>(value.kind);
        result.area = haylen::core::ContractValues::toC(value.area);
        return result;
    }
    [[nodiscard]] static Link2D fromC(const HaylenNavigation2DLink2D& value) noexcept {
        Link2D result;
        result.from = haylen::core::ContractValues::fromC(value.from);
        result.to = haylen::core::ContractValues::fromC(value.to);
        result.radius = value.radius;
        result.bidirectional = value.bidirectional;
        result.kind = static_cast<LinkKind2D>(value.kind);
        result.area = haylen::core::ContractValues::fromC(value.area);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation2d
