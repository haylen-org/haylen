#include "3d/gltf/LimitOptions3D.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>

#include "haylen/core/JsonReader.hpp"
#include "haylen/core/SimilarName.hpp"

namespace haylen::gltf {

GltfLimits3D LimitOptions3D::read(const core::JsonReader& options) {
    static constexpr std::array<std::string_view, 13> kNames = GltfLimits3D::getNames();
    GltfLimits3D limits;
    const std::optional<core::JsonReader> given = options.find("limits");
    if (!given) {
        return limits;
    }

    if (!given->isObject()) {
        given->fail("an object of limits, such as \"maxObjects\"");
    }

    for (const auto& [name, value] : given->getValue().items()) {
        if (std::ranges::find(kNames, name) == kNames.end()) {
            given->failUnknownKey(name, core::SimilarName(name, kNames));
        }
    }

    limits.visit([&given](std::string_view name, auto& value) { given->readInto(name, value); });
    return limits;
}

} // namespace haylen::gltf
