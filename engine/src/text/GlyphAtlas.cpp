#include "text/GlyphAtlas.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "haylen/core/Result.hpp"
#include "text/GlyphFields.hpp"

namespace haylen::text {

GlyphAtlas::GlyphAtlas(graphics::Device& graphicsDevice, std::shared_ptr<const FontFile> fontFile, float pixelScale, int spreadPixels, int size, std::weak_ptr<GlyphFields> glyphFields, std::uint32_t firstPage) : device(graphicsDevice), file(std::move(fontFile)), scale(pixelScale), spread(spreadPixels), fields(std::move(glyphFields)), firstSide(roundUp(size, graphicsDevice.getMaxTextureSize())), nextPage(firstPage) {
    addPage();
    device.follow({.refill = [this] { refill(); }}, lifetime.getLifetime());
    if (const std::shared_ptr<GlyphFields> maker = fields.lock()) {
        maker->add(*this);
    }
}

GlyphAtlas::~GlyphAtlas() {
    if (const std::shared_ptr<GlyphFields> maker = fields.lock()) {
        maker->remove(*this);
    }
}

int GlyphAtlas::roundUp(int side, int most) noexcept {
    return std::min(static_cast<int>(std::bit_ceil(static_cast<unsigned>(side))), most);
}

// A glyph that does not fit the last page grows it, and one that a page of the largest side has no room for starts another page.
GlyphAtlas::Place GlyphAtlas::add(std::uint32_t glyph, const DistanceField& box) {
    const int most = device.getMaxTextureSize();
    if (box.width > most - 2 || box.height > most - 2) {
        throw std::runtime_error("The glyph is larger than the largest font atlas the device can hold.");
    }

    const int side = roundUp(std::max({kPageSide, firstSide, box.width + 2, box.height + 2}), most);
    if (pages.empty()) {
        addPage();
    }

    while (!findPlace(pages.back(), box)) {
        if (!grow(side)) {
            addPage();
        }
    }

    Page& page = pages.back();
    const Place place{.page = page.number, .region = {page.cursorX, page.cursorY, box.width, box.height}};
    waiting.push_back({.glyph = glyph, .page = place.page, .box = box, .region = place.region});
    page.frame = getFrame();
    page.cursorX += box.width + 1;
    page.rowHeight = std::max(page.rowHeight, box.height);
    return place;
}

// Every glyph keeps a pixel of padding on each side, on the shelf of the cursor or on a new one.
bool GlyphAtlas::findPlace(Page& page, const DistanceField& box) noexcept {
    if (page.cursorX + box.width + 1 <= page.width && page.cursorY + box.height + 1 <= page.height) {
        return true;
    }

    const bool nextShelfFits = page.cursorX > 1 && box.width + 2 <= page.width && page.cursorY + page.rowHeight + box.height + 2 <= page.height;
    if (page.cursorX + box.width + 1 <= page.width || !nextShelfFits) {
        return false;
    }

    page.cursorX = 1;
    page.cursorY += page.rowHeight + 1;
    page.rowHeight = 0;
    return true;
}

void GlyphAtlas::addPage() {
    makeRoom(countBytes(firstSide, firstSide));
    Page page{.number = nextPage++, .pixels = std::vector<std::uint16_t>(static_cast<std::size_t>(firstSide) * static_cast<std::size_t>(firstSide), 0), .width = firstSide, .height = firstSide, .frame = getFrame()};
    page.texture = device.createDynamicDistanceTexture(page.width, page.height, page.pixels, {.filter = graphics::Texture::Filter::Linear});
    pages.push_back(std::move(page));
}

// Doubling the shorter side keeps the page square or twice as wide as tall, and existing glyphs keep their pixel positions.
bool GlyphAtlas::grow(int side) {
    Page* page = &pages.back();
    const bool wider = page->width <= page->height;
    const int nextWidth = wider ? std::min(page->width * 2, side) : page->width;
    const int nextHeight = wider ? page->height : std::min(page->height * 2, side);
    if (nextWidth <= page->width && nextHeight <= page->height) {
        return false;
    }

    // The draws of the frame before the growth keep the texture that they were measured on, so its glyphs take their pictures now.
    if (std::ranges::any_of(waiting, [page](const Waiting& entry) { return entry.page == page->number && entry.drawn && entry.image == Image::None; })) {
        if (const std::shared_ptr<GlyphFields> maker = fields.lock()) {
            maker->fill(*this);
            upload();
        }
    }

    // The page that grows is in use from now on, so making room never takes it, though it may take the pages before it.
    page->frame = getFrame();
    makeRoom(countBytes(nextWidth, nextHeight) - countBytes(page->width, page->height));
    page = &pages.back();

    std::vector<std::uint16_t> grown(static_cast<std::size_t>(nextWidth) * static_cast<std::size_t>(nextHeight), 0);
    for (int row = 0; row < page->height; ++row) {
        const std::ptrdiff_t from = static_cast<std::ptrdiff_t>(row) * page->width;
        std::copy_n(page->pixels.begin() + from, page->width, grown.begin() + static_cast<std::ptrdiff_t>(row) * nextWidth);
    }

    page->pixels = std::move(grown);
    page->width = nextWidth;
    page->height = nextHeight;
    page->changed.assign(1, {0, 0, nextWidth, nextHeight});
    return true;
}

std::size_t GlyphAtlas::countBytes(int width, int height) noexcept {
    constexpr std::size_t kCopies = 2;
    return static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * sizeof(std::uint16_t) * kCopies;
}

std::size_t GlyphAtlas::getBytes() const noexcept {
    std::size_t bytes = 0;
    for (const Page& page : pages) {
        bytes += countBytes(page.width, page.height);
    }

    return bytes;
}

void GlyphAtlas::makeRoom(std::size_t bytes) {
    if (const std::shared_ptr<GlyphFields> maker = fields.lock()) {
        maker->makeRoom(bytes);
    }
}

std::uint64_t GlyphAtlas::getFrame() const {
    const std::shared_ptr<GlyphFields> maker = fields.lock();
    return maker != nullptr ? maker->getFrame() : 0;
}

// The glyphs of a text mostly lie on the last pages, so the search starts there.
const GlyphAtlas::Page* GlyphAtlas::findPage(std::uint32_t number) const noexcept {
    const auto found = std::find_if(pages.rbegin(), pages.rend(), [number](const Page& page) { return page.number == number; });
    return found != pages.rend() ? &*found : nullptr;
}

GlyphAtlas::Page* GlyphAtlas::findPage(std::uint32_t number) noexcept {
    const auto found = std::find_if(pages.rbegin(), pages.rend(), [number](const Page& page) { return page.number == number; });
    return found != pages.rend() ? &*found : nullptr;
}

const graphics::Texture* GlyphAtlas::draw(std::uint32_t page) noexcept {
    Page* const found = findPage(page);
    if (found == nullptr) {
        return nullptr;
    }

    found->frame = getFrame();
    return &found->texture;
}

const graphics::Texture* GlyphAtlas::findTexture(std::uint32_t page) const noexcept {
    const Page* const found = findPage(page);
    return found != nullptr ? &found->texture : nullptr;
}

bool GlyphAtlas::canDrop(const Page& page, std::uint64_t frame) const noexcept {
    return page.frame + 1 < frame && std::ranges::find(waiting, page.number, &Waiting::page) == waiting.end();
}

std::vector<GlyphAtlas::Page>::const_iterator GlyphAtlas::findOldestPage(std::uint64_t frame) const noexcept {
    auto oldest = pages.end();
    for (auto page = pages.begin(); page != pages.end(); ++page) {
        if (canDrop(*page, frame) && (oldest == pages.end() || page->frame < oldest->frame)) {
            oldest = page;
        }
    }

    return oldest;
}

std::optional<std::uint64_t> GlyphAtlas::findOldest(std::uint64_t frame) const noexcept {
    const auto oldest = findOldestPage(frame);
    return oldest != pages.end() ? std::optional(oldest->frame) : std::nullopt;
}

void GlyphAtlas::dropOldest(std::uint64_t frame) noexcept {
    if (const auto oldest = findOldestPage(frame); oldest != pages.end()) {
        pages.erase(oldest);
    }
}

void GlyphAtlas::sync() {
    if (fields.expired()) {
        build();
    }

    for (Waiting& entry : waiting) {
        entry.drawn = true;
    }

    upload();
}

void GlyphAtlas::build() {
    for (const Waiting& entry : waiting) {
        DistanceField::write(*file, entry.glyph, scale, spread, entry.box, getPixels(entry), getStride(entry));
        markChanged(entry);
    }

    waiting.clear();
}

void GlyphAtlas::hurry(std::uint32_t glyph) noexcept {
    if (const auto found = std::ranges::find(waiting, glyph, &Waiting::glyph); found != waiting.end()) {
        found->urgent = true;
    }
}

void GlyphAtlas::finish() {
    if (std::ranges::none_of(waiting, &Waiting::urgent)) {
        return;
    }

    if (const std::shared_ptr<GlyphFields> maker = fields.lock()) {
        maker->finish(*this);
        upload();
    }
}

// The exact field takes the pixels of the first picture, so nothing that draws the glyph moves. A glyph that an image needed at once has it already.
void GlyphAtlas::receive(std::uint32_t glyph, const core::Result<DistanceField>& built) {
    const auto found = std::ranges::find(waiting, glyph, &Waiting::glyph);
    if (found == waiting.end()) {
        return;
    }

    if (!built.isOk()) {
        waiting.erase(found);
        throw std::runtime_error("A glyph of a font could not be drawn: " + built.getFailure().message);
    }

    const std::span<std::uint16_t> place = getPixels(*found);
    const auto across = static_cast<std::ptrdiff_t>(found->region.width);
    const std::ptrdiff_t stride = getStride(*found);
    for (std::ptrdiff_t row = 0; row < found->region.height; ++row) {
        std::copy_n(built.getValue().distances.begin() + (row * across), across, place.begin() + (row * stride));
    }

    markChanged(*found);
    waiting.erase(found);
}

// A page with glyphs that wait never goes, so every one of them has its page.
std::span<std::uint16_t> GlyphAtlas::getPixels(const Waiting& entry) noexcept {
    Page& page = *findPage(entry.page);
    return std::span(page.pixels).subspan((static_cast<std::size_t>(entry.region.y) * static_cast<std::size_t>(page.width)) + static_cast<std::size_t>(entry.region.x));
}

int GlyphAtlas::getStride(const Waiting& entry) const noexcept {
    return findPage(entry.page)->width;
}

std::int64_t GlyphAtlas::getArea(graphics::Device::Region region) noexcept {
    return static_cast<std::int64_t>(region.width) * region.height;
}

// Neighbors on a shelf join into one region, while glyphs far apart, such as a new one and the exact field of an earlier one, keep regions of their own and never send the page between them. Past the most regions, a glyph joins the one that grows least.
void GlyphAtlas::markChanged(const Waiting& entry) {
    std::vector<graphics::Device::Region>& changed = findPage(entry.page)->changed;
    auto nearest = changed.end();
    std::int64_t least = 0;
    for (auto region = changed.begin(); region != changed.end(); ++region) {
        const std::int64_t wasted = getArea(region->merged(entry.region)) - getArea(*region) - getArea(entry.region);
        if (nearest == changed.end() || wasted < least) {
            nearest = region;
            least = wasted;
        }
    }

    const bool joins = nearest != changed.end() && (least <= getArea(entry.region) || changed.size() >= kMostRegions);
    if (joins) {
        *nearest = nearest->merged(entry.region);
    } else {
        changed.push_back(entry.region);
    }
}

// A page changes in place, so the glyphs that the draws of a frame add upload once, as the regions that hold them, while a page that grew becomes a new texture.
void GlyphAtlas::upload() {
    for (Page& page : pages) {
        if (page.changed.empty()) {
            continue;
        }

        if (page.texture.getWidth() == page.width && page.texture.getHeight() == page.height) {
            const std::span<const std::uint16_t> pixels(page.pixels);
            const std::size_t rowBytes = static_cast<std::size_t>(page.width) * sizeof(std::uint16_t);
            for (const graphics::Device::Region region : page.changed) {
                const std::size_t first = (static_cast<std::size_t>(region.y) * static_cast<std::size_t>(page.width)) + static_cast<std::size_t>(region.x);
                const std::span<const std::uint16_t> rows = pixels.subspan(first);
                device.updateTextureRegion(page.texture, 0, std::span(reinterpret_cast<const std::uint8_t*>(rows.data()), rows.size_bytes()), region, rowBytes);
            }
        } else {
            page.texture = device.createDynamicDistanceTexture(page.width, page.height, page.pixels, {.filter = graphics::Texture::Filter::Linear});
        }

        page.changed.clear();
    }
}

void GlyphAtlas::refill() {
    for (Page& page : pages) {
        page.changed.assign(1, {0, 0, page.width, page.height});
    }

    upload();
}

} // namespace haylen::text
