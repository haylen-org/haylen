// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `242521a4080035f64603bbadcb3fc01c049a87db7fc1b1cb9ae04710f04cc03d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/navigation/LinkKind3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// A link between two points of a mesh that an agent crosses by its kind, such as a jump over a gap.
struct Link3D {
    static constexpr std::uint64_t kType = HAYLEN_NAVIGATION3D_LINK3D_TYPE;
    static constexpr std::string_view kTypeName = "haylen.navigation3d.Link3D";

    haylen::math::Vec3 start{};
    haylen::math::Vec3 end{};
    float radius{};
    bool bidirectional{};
    LinkKind3D kind{};
    std::string_view area{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNavigation3DLink3D toC(const Link3D& value) noexcept {
        HaylenNavigation3DLink3D result{};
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
    [[nodiscard]] static Link3D fromC(const HaylenNavigation3DLink3D& value) noexcept {
        Link3D result;
        result.start = haylen::core::ContractValues::fromC(value.start);
        result.end = haylen::core::ContractValues::fromC(value.end);
        result.radius = value.radius;
        result.bidirectional = value.bidirectional;
        result.kind = static_cast<LinkKind3D>(value.kind);
        result.area = haylen::core::ContractValues::fromC(value.area);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::navigation3d
