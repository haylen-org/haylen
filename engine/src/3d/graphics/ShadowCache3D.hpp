#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/ShadowAtlas3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Keeps the tiles of spot lights and of the faces of point lights in the right half of the shadow atlas from one frame to the next. Every frame the views ask for the tiles of the lights they take, each wanting a texel for each pixel that the light covers on its screen, and the cache gives each tile the power of 2 that holds the most that a view wants, between the smallest and the largest side of its kind, halves the largest tiles while they do not fit together, and keeps a tile where it lies while its side holds. A tile draws again only when the digest of what it shows changes, its light or one of its casters, when it moves, or in every frame while a caster has a surface shader whose vertex hook may move it, so the shadows of what holds still stay in the atlas without a draw, and a tile that no view asks for leaves the atlas.
class ShadowCache3D final {
  public:
    // The tile of one face of one light: its world, the place of the light among the lights of the world and the face of its cube, 0 for a spot light. The world is a key alone, which the cache never reads outside the frame of the views that hold it.
    struct Key {
        const RenderWorld3D* world = nullptr;
        std::uint32_t light = 0;
        std::uint32_t face = 0;

        [[nodiscard]] bool operator==(const Key&) const noexcept = default;
    };

    // A tile of the cache: what it shows, the buffer of the instances of its world in this frame, the most texels a view wants on its side with the largest part of them that a view leaves it, the part that its side took last, its side and its pixels in the atlas, whether a view asked for it in this frame, the digest of what it shows and of what it held when it last drew, and its tile with its casters and what the blocks of the views hold for it.
    struct Entry {
        Key key;
        lighting3d::Light3D light;
        std::size_t buffer = 0;
        float texels = 0.0F;
        float share = 1.0F;
        float sizedShare = 1.0F;
        int size = 0;
        int nextSize = 0;
        int wantedSize = 0;
        std::optional<math::Rect2D> pixels;
        bool requested = false;
        bool drawn = false;
        std::uint64_t digest = 0;
        std::uint64_t drawnDigest = 0;
        ShadowPlanner3D::Tile tile;
        ShadowPlanner3D::Slot slot;

        // Whether the tile draws in this frame, which a tile whose casters a vertex hook may move does in every frame.
        [[nodiscard]] bool isDirty() const noexcept {
            return !drawn || tile.hooked || digest != drawnDigest;
        }
    };

    explicit ShadowCache3D(const ShadowPlanner3D& planner);

    // Starts a frame, in which no view asked for a tile yet, with what the quality gives the lights that leave their values to it. Once the planner gave the atlas another size, every tile leaves it and takes a place in the new one.
    void begin(const Quality3D::Shadows& value);

    // Asks for the tile of a face of a light that wants the texels on its side, of which it takes a part while the renderer lowers the quality, and returns its entry, which holds the most that any view of the frame wants and which `getPlaced` finds once `place` moved the entries, or nothing once the frame asked for as many tiles as the region holds at the smallest side.
    [[nodiscard]] std::optional<std::size_t> request(const Key& key, const lighting3d::Light3D& light, std::size_t buffer, float texels, float share);

    // Lets go of the tiles that no view asked for and gives the others their sides and their pixels.
    void place();

    // Prepares the tile of an entry at its pixels, its casters and the digest of what it shows, which the entries of a frame do side by side.
    void prepare(std::size_t entry);

    // Records that the tile of an entry drew what it shows.
    void markDrawn(std::size_t entry) noexcept;

    // Draws every tile again, since the atlas that held them went with its GPU device.
    void forgetDrawn() noexcept;

    // The entry that `request` returned in this frame, where `place` moved it.
    [[nodiscard]] std::size_t getPlaced(std::size_t requested) const noexcept {
        return moves[requested];
    }

    // How many tiles of the frame are smaller than their views want, since the region has no room for them all.
    [[nodiscard]] std::size_t getReducedCount() const noexcept {
        return reduced;
    }

    [[nodiscard]] std::span<const Entry> getEntries() const noexcept {
        return entries;
    }

  private:
    // The share by which the texels a view wants may pass the side of a tile, or fall below half of it, before the side changes, so a light that the view nears or leaves keeps its tile across small changes.
    static constexpr float kHysteresis = 0.15F;

    [[nodiscard]] static ShadowAtlas3D makeAtlas(const ShadowPlanner3D& shadows);
    [[nodiscard]] int chooseSize(const Entry& entry) const noexcept;
    [[nodiscard]] std::size_t getCapacity() const noexcept;
    void fitRegion();
    void release(Entry& entry);
    [[nodiscard]] bool allocate(Entry& entry);

    const ShadowPlanner3D& planner;
    Quality3D::Shadows quality;
    ShadowAtlas3D atlas;
    std::vector<Entry> entries;
    std::vector<std::uint32_t> order;
    std::vector<std::size_t> moves;
    std::size_t asked = 0;
    std::size_t reduced = 0;
};

} // namespace haylen::graphics3d
