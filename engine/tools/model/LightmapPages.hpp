#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace haylen::tools::model {

// Packs the regions of the copies of the meshes of a scene into lightmap pages, square images of one side whose rows and columns past the last region leave. The copies that one node draws together share one page, since they share one material. The same regions always take the same places.
class LightmapPages final {
  public:
    // The texels that every region repeats around itself, so no filter reads the region beside it.
    static constexpr int kBorder = 2;

    struct Size {
        int width = 0;
        int height = 0;
    };

    // The regions of the copies of one node, where a region without a width takes no place.
    struct Group {
        std::vector<Size> regions{};
    };

    // Where a region lies in its page, without its border.
    struct Place {
        int x = 0;
        int y = 0;
    };

    struct Layout {
        // The size of each page.
        std::vector<Size> pages{};

        // The page of each group and the places of its regions.
        std::vector<std::size_t> groupPages{};
        std::vector<std::vector<Place>> places{};
    };

    LightmapPages() = delete;

    // Returns nothing for a group whose regions do not fit one page of the side, whose place `tooLarge` takes.
    [[nodiscard]] static std::optional<Layout> pack(std::span<const Group> groups, int side, std::size_t& tooLarge);

  private:
    // The sides of a page are whole blocks of the texture formats that compress.
    static constexpr int kBlock = 4;

    // A row of regions in a page, as tall as its first one.
    struct Shelf {
        int top = 0;
        int height = 0;
        int right = 0;
    };

    struct Page {
        std::vector<Shelf> shelves{};
        int bottom = 0;
        int right = 0;
    };

    [[nodiscard]] static std::optional<std::vector<Place>> place(const Group& group, int side, Page& page);
    [[nodiscard]] static std::optional<Place> placeRegion(Size region, int side, Page& page);
};

} // namespace haylen::tools::model
