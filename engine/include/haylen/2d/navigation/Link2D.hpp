// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `18bfe7cebfb24981b52c757664dd2b1416d69f88fae40ff1a8feeffa8c3c2b80`.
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

    haylen::math::Vec2 start{};
    haylen::math::Vec2 end{};
    float radius{};
    bool bidirectional{};
    LinkKind2D kind{};
    std::string_view area{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation2DLink2D toC(const Link2D& value) noexcept {
        HaylenNavigation2DLink2D result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.start = haylen::core::ContractValues::toC(value.start);
        result.end = haylen::core::ContractValues::toC(value.end);
        result.radius = value.radius;
        result.bidirectional = value.bidirectional;
        result.kind = static_cast<std::uint32_t>(value.kind);
        result.area = haylen::core::ContractValues::toC(value.area);
        return result;
    }
    [[nodiscard]] static Link2D fromC(const HaylenNavigation2DLink2D& value) noexcept {
        Link2D result;
        result.start = haylen::core::ContractValues::fromC(value.start);
        result.end = haylen::core::ContractValues::fromC(value.end);
        result.radius = value.radius;
        result.bidirectional = value.bidirectional;
        result.kind = static_cast<LinkKind2D>(value.kind);
        result.area = haylen::core::ContractValues::fromC(value.area);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation2d
