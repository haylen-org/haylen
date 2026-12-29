#pragma once

#include <memory>

#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::test {

// The documents of a sprite atlas and of a skeleton that its skin draws from, which the tests of skeletons in C++ and in Lua load.
class SkeletonFiles final {
  public:
    // Reads a skeleton document as the file `hero.skeleton`, whose atlas is `kAtlas` over a blank texture of the device.
    [[nodiscard]] static std::shared_ptr<animation2d::Skeleton2D> load(graphics::Device& device, const char* document = kSkeleton) {
        auto atlas = std::make_shared<animation2d::SpriteAtlas2D>(animation2d::SpriteAtlas2D::parse(nlohmann::ordered_json::parse(kAtlas), device.createTexture(graphics::Image(64, 96))));
        return std::make_shared<animation2d::Skeleton2D>(animation2d::Skeleton2D::parse(core::Json::parse(document), "hero.skeleton2d", atlas));
    }

    // clang-format off
    static constexpr const char* kAtlas = R"({
        "frames": {
            "body": {"frame": {"x": 0, "y": 0, "w": 32, "h": 64}},
            "arm": {"frame": {"x": 32, "y": 0, "w": 32, "h": 8}},
            "blade": {"frame": {"x": 32, "y": 8, "w": 32, "h": 8}},
            "cape": {"frame": {"x": 0, "y": 64, "w": 32, "h": 32}}
        },
        "meta": {"image": "hero.png"}
    })";
    // clang-format on

    // A body with an upper arm and a forearm, a sword skin, a cape mesh, an aim constraint and three clips.
    // clang-format off
    static constexpr const char* kSkeleton = R"({
        "atlas": "hero.json",
        "bones": [
            {"name": "root"},
            {"name": "body", "parent": "root", "y": -32, "length": 32},
            {"name": "upper", "parent": "body", "x": 10, "y": -20, "rotation": 90, "length": 30},
            {"name": "lower", "parent": "upper", "x": 30, "length": 30},
            {"name": "aim", "parent": "root", "x": 100}
        ],
        "slots": [
            {"name": "body", "bone": "body", "attachment": "body"},
            {"name": "cape", "bone": "body", "attachment": "cape"},
            {"name": "hand", "bone": "lower", "attachment": "fist"},
            {"name": "tip", "bone": "lower", "attachment": "tip"}
        ],
        "skins": {
            "default": {
                "body": {"body": {}},
                "cape": {"cape": {"type": "mesh", "vertices": [0, 0, 10, 0, 10, 10, 0, 10], "uvs": [0, 0, 1, 0, 1, 1, 0, 1], "triangles": [0, 1, 2, 0, 2, 3]}},
                "hand": {"fist": {"frame": "arm"}},
                "tip": {"tip": {"type": "point", "x": 30}}
            },
            "sword": {"hand": {"fist": {"frame": "blade"}}}
        },
        "ik": [{"name": "reach", "bones": ["upper", "lower"], "target": "aim", "mix": 0}],
        "clips": {
            "wave": {"bones": {"upper": {"rotate": [{"time": 0, "value": 0}, {"time": 1, "value": -90}]}}, "events": [{"time": 0.5, "name": "step", "data": {"foot": "left", "weight": 2}}]},
            "lift": {"bones": {"body": {"translate": [{"time": 0, "x": 0, "y": 0}, {"time": 1, "x": 0, "y": -10}]}}},
            "flap": {"deform": {"cape": {"cape": [{"time": 0, "offsets": [0, 0, 0, 0, 0, 0, 0, 0]}, {"time": 1, "offsets": [0, 0, 4, 0, 4, 0, 0, 0]}]}}, "slots": {"hand": {"attachment": [{"time": 0, "name": "fist"}, {"time": 0.5, "name": ""}]}}}
        }
    })";
    // clang-format on

    // A body whose clips key the target `aura` of the track `test.glow` of a plugin, which the clip `idle` moves from 0 to 1 over its second and the clips `walk` and `run` hold at 2 and 4, while the clip `still` leaves it unkeyed.
    // clang-format off
    static constexpr const char* kGlowingSkeleton = R"({
        "atlas": "hero.json",
        "bones": [{"name": "root"}],
        "clips": {
            "idle": {"duration": 1, "tracks": {"test.glow": {"aura": [{"time": 0, "value": 0}, {"time": 1, "value": [1, 0.5]}]}}},
            "walk": {"duration": 1, "tracks": {"test.glow": {"aura": [{"time": 0, "value": 2}]}}},
            "run": {"duration": 1, "tracks": {"test.glow": {"aura": [{"time": 0, "value": 4}]}}},
            "still": {"duration": 1}
        }
    })";
    // clang-format on
};

} // namespace haylen::test
