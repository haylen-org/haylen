#pragma once

namespace haylen::test {

// The documents of sprite atlases with frames, tags and slices, which the tests of atlases in C++ and in Lua load.
class SpriteAtlasFiles final {
  public:
    // clang-format off
    static constexpr const char* kTaggedAtlas = R"({
        "frames": [
            {"filename": "hero 0", "frame": {"x": 0, "y": 0, "w": 8, "h": 16}, "rotated": false, "trimmed": true, "spriteSourceSize": {"x": 4, "y": 0, "w": 8, "h": 16}, "sourceSize": {"w": 16, "h": 16}, "duration": 100},
            {"filename": "hero 1", "frame": {"x": 8, "y": 0, "w": 16, "h": 16}, "duration": 200},
            {"filename": "hero 2", "frame": {"x": 24, "y": 0, "w": 16, "h": 16}, "duration": 100},
            {"filename": "panel", "frame": {"x": 0, "y": 16, "w": 32, "h": 16}, "duration": 100}
        ],
        "meta": {
            "image": "hero.png",
            "frameTags": [
                {"name": "walk", "from": 0, "to": 2, "direction": "forward"},
                {"name": "back", "from": 0, "to": 2, "direction": "reverse"},
                {"name": "bounce", "from": 0, "to": 2, "direction": "pingpong"},
                {"name": "hit", "from": 1, "to": 2, "direction": "forward", "repeat": "1"}
            ],
            "slices": [
                {"name": "panel", "keys": [{"frame": 3, "bounds": {"x": 0, "y": 0, "w": 32, "h": 16}, "center": {"x": 4, "y": 4, "w": 24, "h": 8}}]},
                {"name": "marker", "keys": [{"frame": 0, "bounds": {"x": 0, "y": 0, "w": 2, "h": 2}}]}
            ]
        }
    })";

    // Four frames of 32 by 32, the second trimmed by 8 pixels on its left, with a hitbox from the second frame to the third, a hand point on every frame and a pivot on the feet.
    static constexpr const char* kPunchAtlas = R"({
        "frames": [
            {"filename": "punch 0", "frame": {"x": 0, "y": 0, "w": 32, "h": 32}, "duration": 100},
            {"filename": "punch 1", "frame": {"x": 32, "y": 0, "w": 24, "h": 32}, "spriteSourceSize": {"x": 8, "y": 0, "w": 24, "h": 32}, "sourceSize": {"w": 32, "h": 32}, "duration": 100, "data": "swing, whoosh"},
            {"filename": "punch 2", "frame": {"x": 56, "y": 0, "w": 32, "h": 32}, "duration": 100},
            {"filename": "punch 3", "frame": {"x": 88, "y": 0, "w": 32, "h": 32}, "duration": 100, "data": "recover"}
        ],
        "meta": {
            "image": "fighter.png",
            "frameTags": [{"name": "punch", "from": 0, "to": 3, "direction": "forward"}],
            "slices": [
                {"name": "hit", "keys": [{"frame": 1, "bounds": {"x": 20, "y": 8, "w": 10, "h": 6}, "pivot": {"x": -4, "y": 22}}, {"frame": 3, "bounds": {"x": 0, "y": 0, "w": 0, "h": 0}}]},
                {"name": "hand", "data": "point", "keys": [{"frame": 0, "bounds": {"x": 18, "y": 12, "w": 4, "h": 4}}]}
            ]
        }
    })";
    // clang-format on
};

} // namespace haylen::test
