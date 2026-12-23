#include "model/LightmapPages.hpp"

#include <algorithm>
#include <numeric>
#include <tuple>
#include <utility>

namespace haylen::tools::model {

// Tall groups go first, so the shelves of a page hold regions of about one height.
std::optional<LightmapPages::Layout> LightmapPages::pack(std::span<const Group> groups, int side, std::size_t& tooLarge) {
    std::vector<std::size_t> order(groups.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    // clang-format off
    const auto measure = [groups](std::size_t group) {
        int height = 0;
        long long area = 0;
        for (const Size& region : groups[group].regions) {
            height = std::max(height, region.height);
            area += static_cast<long long>(region.width) * region.height;
        }

        return std::tuple(-height, -area, group);
    };
    // clang-format on
    std::ranges::sort(order, {}, measure);

    Layout layout{.groupPages = std::vector<std::size_t>(groups.size()), .places = std::vector<std::vector<Place>>(groups.size())};
    std::vector<Page> pages;
    for (const std::size_t group : order) {
        std::optional<std::vector<Place>> places;
        std::size_t page = 0;
        for (; page < pages.size() && !places; ++page) {
            places = place(groups[group], side, pages[page]);
        }

        if (!places) {
            places = place(groups[group], side, pages.emplace_back());
            page = pages.size();
        }

        if (!places) {
            tooLarge = group;
            return std::nullopt;
        }

        layout.groupPages[group] = page - 1;
        layout.places[group] = std::move(*places);
    }

    // clang-format off
    const auto round = [side](int length) {
        return std::min((length + kBlock - 1) / kBlock * kBlock, side);
    };
    // clang-format on
    for (const Page& page : pages) {
        layout.pages.push_back({.width = round(page.right), .height = round(page.bottom)});
    }

    return layout;
}

// The page changes only when it takes every region of the group.
std::optional<std::vector<LightmapPages::Place>> LightmapPages::place(const Group& group, int side, Page& page) {
    std::vector<std::size_t> order(group.regions.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::stable_sort(order, std::greater{}, [&group](std::size_t region) { return group.regions[region].height; });

    Page filled = page;
    std::vector<Place> places(group.regions.size());
    for (const std::size_t region : order) {
        if (group.regions[region].width == 0) {
            continue;
        }

        const std::optional<Place> found = placeRegion(group.regions[region], side, filled);
        if (!found) {
            return std::nullopt;
        }

        places[region] = *found;
    }

    page = std::move(filled);
    return places;
}

// A region takes the lowest shelf that is tall enough, unless it would leave more than half of that shelf empty while the page still has room below.
std::optional<LightmapPages::Place> LightmapPages::placeRegion(Size region, int side, Page& page) {
    const int width = region.width + 2 * kBorder;
    const int height = region.height + 2 * kBorder;
    if (width > side || height > side) {
        return std::nullopt;
    }

    Shelf* best = nullptr;
    for (Shelf& shelf : page.shelves) {
        if (shelf.height >= height && shelf.right + width <= side && (best == nullptr || shelf.height < best->height)) {
            best = &shelf;
        }
    }

    const bool room = page.bottom + height <= side;
    if (best == nullptr || (room && best->height > 2 * height)) {
        if (!room) {
            return std::nullopt;
        }

        best = &page.shelves.emplace_back(Shelf{.top = page.bottom, .height = height});
        page.bottom += height;
    }

    const Place place{.x = best->right + kBorder, .y = best->top + kBorder};
    best->right += width;
    page.right = std::max(page.right, best->right);
    return place;
}

} // namespace haylen::tools::model
