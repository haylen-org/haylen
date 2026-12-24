#include "haylen/3d/graphics/ModelAtlas3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "3d/graphics/CellShelves3D.hpp"
#include "3d/graphics/ModelReach3D.hpp"
#include "3d/graphics/SunShift3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelSounds3D.hpp"
#include "haylen/3d/graphics/RenderSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ViewCells3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::graphics3d {

// A picture keeps its size in the pixels of its page, and the page keeps a corner without a picture, whose transparent pixels a model shows until it drew once.
struct ModelAtlas3D::Page {
    // The side of the images that draw the changed cells, which grows in steps at once and shrinks after calm frames, so the images of the view keep their size from frame to frame.
    struct Extent {
        static constexpr int kStep = 64;
        static constexpr int kCalmFrames = 120;

        int size = 0;
        int needed = 0;
        int calm = 0;

        [[nodiscard]] int fit(int pixels, int limit) noexcept {
            const int stepped = std::min((pixels + kStep - 1) / kStep * kStep, limit);
            if (stepped >= size) {
                *this = {.size = stepped};
                return size;
            }

            needed = std::max(needed, stepped);
            if (++calm >= kCalmFrames) {
                *this = {.size = needed};
            }

            return size;
        }
    };

    static constexpr int kCorner = 8;

    // The pixels around each picture that belong to its cell, which a linear filter reads at the edge of the picture instead of the cell beside it.
    static constexpr int kBorder = 2;

    Page(graphics::RenderTarget target, int size) : image(std::move(target)), side(size), shelves(size) {
        reset();
    }

    void reset() {
        shelves = CellShelves3D(side);
        cells = std::make_shared<ViewCells3D>(image);
        static_cast<void>(shelves.take(kCorner, kCorner));
        count = 0;
    }

    graphics::RenderTarget image;
    int side = 0;
    CellShelves3D shelves;
    std::shared_ptr<ViewCells3D> cells;
    std::size_t count = 0;
    Extent width{};
    Extent height{};
};

// The pixels around the picture of a model that no other picture takes, so its shadow falls on no other model.
struct ModelAtlas3D::Margins {
    int left = 0;
    int right = 0;
    int top = 0;
    int bottom = 0;

    [[nodiscard]] bool contains(const Margins& other) const noexcept {
        return left >= other.left && right >= other.right && top >= other.top && bottom >= other.bottom;
    }
};

struct ModelAtlas3D::Entry {
    Model3D model;
    ModelReach3D::Reach reach{};
    float scale = 1.0F;

    // The size of the picture in units of the design, and how far its middle lies over the origin of the model on the screen, in meters.
    float width = 0.0F;
    float height = 0.0F;
    float middle = 0.0F;
    nodes3d::Node3D holder{};
    nodes3d::Node3D node{};
    Page* page = nullptr;
    std::uint32_t cell = ViewCells3D::kNone;

    // The part of the page that the picture takes with its margins, the place of the origin of the model in the page and how far the origin stands along the view, in meters.
    math::Rect2D room{};
    Margins margins{};
    math::Vec2 origin{};
    float depth = 0.0F;
    AtlasModel3D::Sprite sprite{};
    bool shown = false;
};

void ModelAtlas3D::Options::check() const {
    if (!std::isfinite(unitsPerMeter) || unitsPerMeter <= 0.0F) {
        throw std::invalid_argument("The \"unitsPerMeter\" of a model atlas must be a finite number above 0.");
    }

    if (!math::AngleLimit::quarterTurn().holds(pitch)) {
        throw std::invalid_argument("The \"pitch\" of a model atlas must lie from 0, at the side of the models, to a quarter turn over them, in radians.");
    }

    if (!std::isfinite(yaw)) {
        throw std::invalid_argument("The \"yaw\" of a model atlas must be a finite number of radians.");
    }

    if (!std::isfinite(resolution) || resolution <= 0.0F) {
        throw std::invalid_argument("The \"resolution\" of a model atlas must be a finite number above 0.");
    }

    if (pageSize < 1) {
        throw std::invalid_argument("The \"pageSize\" of a model atlas must be a number of pixels above 0.");
    }

    if (exposure && (!std::isfinite(*exposure) || *exposure <= 0.0F)) {
        throw std::invalid_argument("The \"exposure\" of a model atlas must be a finite number above 0.");
    }
}

void ModelAtlas3D::ModelOptions::check() const {
    for (const float value : {width.value_or(1.0F), height.value_or(1.0F), scale}) {
        if (!std::isfinite(value) || value <= 0.0F) {
            throw std::invalid_argument("The \"width\", the \"height\" and the \"scale\" of a model of an atlas must be finite numbers above 0.");
        }
    }
}

ModelAtlas3D::ModelAtlas3D(core::Engine& running, Graphics3DPlugin& plugin, Options value, const core::Lifetime& owner) : engine(running), graphics(plugin), options(std::move(value)) {
    options.check();
    options.pitch = math::AngleLimit::quarterTurn().toExact(options.pitch);
    const Camera3D start = graphics.makeCamera();
    camera.projection = Camera3D::Projection::Orthographic;
    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), options.yaw) * math::Quat::fromAxisAngle(math::Vec3::right(), -options.pitch);
    camera.clearColor = math::Color::transparent();
    camera.lodFadeDuration = 0.0F;
    camera.samples = options.samples ? options.samples : start.samples;
    camera.exposure = options.exposure.value_or(start.exposure);
    camera.post.toneMapping = options.toneMapping.value_or(start.post.toneMapping);

    world = engine.getService<nodes::NodesPlugin>().createWorld();
    renderWorld = graphics.getRenderWorld(*world);
    ambient = renderWorld->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = math::Color::fromHex(0x9EBDFFFFU), .groundColor = math::Color::fromHex(0x524538FFU), .intensity = 0.9F});
    sun = renderWorld->addLight({.type = lighting3d::Light3D::Type::Directional, .color = math::Color::fromHex(0xFFF2DBFFU), .intensity = 3.0F, .direction = {-0.6F, -2.0F, -0.9F}});
    density = measureDensity();
    if (options.shadows) {
        // One map holds the shadows of a view, whose models all stand between the planes of the camera.
        lighting3d::Light3D light = renderWorld->getLight(sun);
        light.shadowCascades = 1;
        light.shadowCascadeBlend = 0.0F;
        light.shadowDistance = kShadowDistance;
        light.shadowDistanceFade = 0.0F;
        renderWorld->setLight(sun, light);
        sunDirection = getSunDirection();
        takeShift(findShift());
    }

    // clang-format off
    engine.getGraphics().follow({.refill = [this] {
        for (const std::unique_ptr<Page>& page : pages) {
            page->cells->forgetImage();
        }
    }}, lifetime.getLifetime());
    // clang-format on
    stopping = graphics.getLifetime().onEnd([this] { destroy(); });
    ending = owner.onEnd([this] { destroy(); });
}

ModelAtlas3D::~ModelAtlas3D() {
    ending.disconnect();
    stopping.disconnect();
    destroy();
}

void ModelAtlas3D::destroy() noexcept {
    entries.clear();
    pages.clear();
    renderWorld.reset();
    world.reset();
}

void ModelAtlas3D::checkLive() const {
    if (!world) {
        throw std::logic_error("The model atlas is destroyed, so it draws no models.");
    }
}

nodes::World& ModelAtlas3D::getWorld() const {
    checkLive();
    return *world;
}

const std::shared_ptr<RenderWorld3D>& ModelAtlas3D::getRenderWorld() const {
    checkLive();
    return renderWorld;
}

LightInstance3D ModelAtlas3D::getAmbient() const {
    checkLive();
    return ambient;
}

LightInstance3D ModelAtlas3D::getSun() const {
    checkLive();
    return sun;
}

bool ModelAtlas3D::isCastingShadows() const {
    checkLive();
    return shift && renderWorld->containsLight(sun) && renderWorld->getLight(sun).castsShadows;
}

bool ModelAtlas3D::isPaused() const {
    checkLive();
    return world->isPaused();
}

void ModelAtlas3D::setPaused(bool value) {
    checkLive();
    world->setPaused(value);
}

std::size_t ModelAtlas3D::getModelCount() const noexcept {
    return entries.size();
}

std::size_t ModelAtlas3D::getPageCount() const noexcept {
    return pages.size();
}

// The upright cylinder of the model turns under the camera, so its picture is as wide as the cylinder and as high as its sides and the ellipse of its ends look from the angle of the camera.
AtlasModel3D ModelAtlas3D::addModel(const std::shared_ptr<ModelAtlas3D>& atlas, const Model3D& model, const ModelOptions& modelOptions) {
    atlas->checkLive();
    modelOptions.check();
    for (std::size_t mesh = 0; mesh < model.getMeshes().size(); ++mesh) {
        if (model.getSplats(mesh)) {
            throw std::invalid_argument("A model atlas draws no gaussian splats, which blend over the whole view. Draw the model \"" + model.getFile() + "\" with a camera of its own into a render target.");
        }
    }

    const auto twin = std::ranges::find_if(atlas->entries, [&model](const auto& held) { return held.second->model == model; });
    const std::optional<ModelReach3D::Reach> reach = twin != atlas->entries.end() ? std::optional(twin->second->reach) : ModelReach3D::measure(model);
    if (!reach) {
        throw std::invalid_argument("The model \"" + model.getFile() + "\" has no mesh to show in a model atlas.");
    }

    const float raised = std::cos(atlas->options.pitch);
    const float laid = std::sin(atlas->options.pitch) * reach->radius;
    const float unit = atlas->options.unitsPerMeter * modelOptions.scale;
    auto entry = std::make_unique<Entry>(Entry{
        .model = model,
        .reach = *reach,
        .scale = modelOptions.scale,
        .width = modelOptions.width.value_or(2.0F * reach->radius * unit),
        .height = modelOptions.height.value_or(((reach->top - reach->bottom) * raised + 2.0F * laid) * unit),
        .middle = (reach->top + reach->bottom) * 0.5F * raised * modelOptions.scale,
    });
    nodes3d::NodeTree3D& tree = *atlas->world->getTree<nodes3d::NodeTree3D>();
    entry->holder = tree.add({.name = "model"});
    try {
        if (atlas->shift && !atlas->holdsShadow(*entry, *atlas->shift)) {
            atlas->takeShift(nullptr);
            atlas->placeAll();
        }

        atlas->take(*entry);
        entry->node = atlas->graphics.instantiate(model, tree, entry->holder, {});
    } catch (...) {
        atlas->give(*entry);
        entry->holder.destroy();
        throw;
    }

    atlas->silence(*entry, model);
    const std::uint64_t key = entry->holder.getKey();
    atlas->entries.emplace(key, std::move(entry));
    return {atlas, key};
}

void ModelAtlas3D::silence(const Entry& entry, const Model3D& model) const {
    if (const std::shared_ptr<ModelSounds3D> sounds = graphics.getSounds(entry.node)) {
        sounds->setVolume(0.0F);
    }

    std::size_t lights = 0;
    std::vector<nodes3d::Node3D> found{entry.node};
    for (std::size_t index = 0; index < found.size(); ++index) {
        const nodes3d::Node3D node = found[index];
        if (nodes::Component light = node.findComponent(graphics.getLightType()); light.isValid()) {
            light.remove();
            ++lights;
        }

        for (const nodes3d::Node3D& child : node.getChildren()) {
            found.push_back(child);
        }
    }

    if (lights > 0) {
        core::Log::warning("The model \"{}\" brings {} lights, which a model atlas leaves out, since they would shine on its other models too. Light the models with the sun, the ambient light and the environment of the atlas.", model.getFile(), lights);
    }
}

const ModelAtlas3D::Entry& ModelAtlas3D::getEntry(std::uint64_t key) const {
    checkLive();
    const auto found = entries.find(key);
    if (found == entries.end()) {
        throw std::logic_error("The model was removed from its atlas.");
    }

    return *found->second;
}

nodes3d::Node3D ModelAtlas3D::getNode(std::uint64_t key) const {
    return getEntry(key).node;
}

graphics::Texture ModelAtlas3D::getTexture(std::uint64_t key) const {
    return getEntry(key).page->image.getTexture();
}

AtlasModel3D::Sprite ModelAtlas3D::getSprite(std::uint64_t key) const {
    const Entry& entry = getEntry(key);
    AtlasModel3D::Sprite sprite = entry.sprite;
    if (!entry.shown && !entry.page->cells->isDrawn(entry.cell)) {
        constexpr auto border = static_cast<float>(Page::kBorder);
        constexpr float inside = static_cast<float>(Page::kCorner) - 2.0F * border;
        sprite.source = {border, border, inside, inside};
    }

    return sprite;
}

bool ModelAtlas3D::contains(std::uint64_t key) const noexcept {
    return entries.contains(key);
}

void ModelAtlas3D::remove(std::uint64_t key) {
    const auto found = entries.find(key);
    if (found == entries.end()) {
        return;
    }

    const std::unique_ptr<Entry> entry = std::move(found->second);
    entries.erase(found);
    give(*entry);
    prunePages();
    shadowsPending = options.shadows && !shift;
    if (entry->holder.isValid()) {
        entry->holder.destroy();
    }
}

// The pixels of a window without an area keep the density that the pages have.
float ModelAtlas3D::measureDensity() const noexcept {
    const math::Vec2 pixels = engine.getFrameComposer().getViewport().getPixelsPerUnit();
    const float largest = std::max(pixels.x, pixels.y);
    if (!(largest > 0.0F)) {
        return density > 0.0F ? density : options.resolution;
    }

    return largest * options.resolution;
}

void ModelAtlas3D::prepare() {
    if (!world) {
        return;
    }

    const float measured = measureDensity();
    const math::Vec3 direction = options.shadows ? getSunDirection() : sunDirection;
    const bool resized = measured != density;
    const bool turned = direction != sunDirection;
    const bool turning = turned && sunTurned;
    sunTurned = turned;
    if (!resized && !turned && !shadowsPending) {
        return;
    }

    // A picture that the device cannot draw fails before any of them moves, so the pages keep what they show.
    if (resized) {
        for (const auto& [key, entry] : entries) {
            static_cast<void>(measurePicture(*entry, measured));
        }
    }

    density = measured;
    sunDirection = direction;
    shadowsPending = false;
    std::unique_ptr<SunShift3D> plane = findShift();
    const bool keeps = plane ? shift && keepsRooms(*plane) : !shift;
    takeShift(std::move(plane));
    if (keeps && !resized) {
        for (const auto& [key, entry] : entries) {
            stand(*entry);
        }

        return;
    }

    // A sun that keeps turning takes room for its next steps too, so most of its frames keep the layout.
    turnRoom = turning ? kTurnStep : 0.0F;
    placeAll();
}

std::unique_ptr<SunShift3D> ModelAtlas3D::findShift() const {
    if (!options.shadows) {
        return nullptr;
    }

    const std::optional<SunShift3D> plane = SunShift3D::find(camera, sunDirection);
    if (!plane || !std::ranges::all_of(entries, [this, &plane](const auto& held) { return holdsShadow(*held.second, *plane); })) {
        return nullptr;
    }

    return std::make_unique<SunShift3D>(*plane);
}

// A light that is gone or that shines from a place has no direction, which no plane takes.
math::Vec3 ModelAtlas3D::getSunDirection() const {
    if (!renderWorld->containsLight(sun)) {
        return {};
    }

    const lighting3d::Light3D& light = renderWorld->getLight(sun);
    return light.type == lighting3d::Light3D::Type::Directional ? light.direction : math::Vec3{};
}

ModelAtlas3D::Margins ModelAtlas3D::measureMargins(const Entry& entry, const SunShift3D& plane, float turn) const {
    const math::Vec2 picture = measurePicture(entry, density);
    const float pixelsPerMeter = options.unitsPerMeter * density;
    const float across = picture.x * 0.5F + static_cast<float>(Page::kBorder);
    const float along = picture.y * 0.5F + static_cast<float>(Page::kBorder);
    const float lowered = entry.middle * pixelsPerMeter;
    const SunShift3D::Room room = plane.measure(entry.reach, entry.scale, turn);

    // A margin past the largest image refuses the shadows whatever its size.
    const auto largest = static_cast<float>(engine.getGraphics().getMaxTextureSize());
    const auto measure = [pixelsPerMeter, largest](float meters, float covered) { return static_cast<int>(std::clamp(std::ceil(meters * pixelsPerMeter - covered), 0.0F, largest)); };
    return {.left = measure(-room.left, across), .right = measure(room.right, across), .top = measure(room.top, along + lowered), .bottom = measure(-room.bottom, along - lowered)};
}

bool ModelAtlas3D::holdsShadow(const Entry& entry, const SunShift3D& plane) const {
    const math::Vec2 picture = measurePicture(entry, density);
    const Margins margins = measureMargins(entry, plane, kTurnStep);
    const int largest = engine.getGraphics().getMaxTextureSize() - Page::kCorner - 2 * Page::kBorder;
    return static_cast<int>(picture.x) + margins.left + margins.right <= largest && static_cast<int>(picture.y) + margins.top + margins.bottom <= largest;
}

bool ModelAtlas3D::keepsRooms(const SunShift3D& plane) const {
    return std::ranges::all_of(entries, [this, &plane](const auto& held) { return held.second->margins.contains(measureMargins(*held.second, plane, 0.0F)); });
}

void ModelAtlas3D::takeShift(std::unique_ptr<SunShift3D> plane) {
    const bool changed = (plane != nullptr) != (shift != nullptr);
    shift = std::move(plane);
    if (changed && renderWorld->containsLight(sun)) {
        lighting3d::Light3D light = renderWorld->getLight(sun);
        light.castsShadows = shift != nullptr;
        renderWorld->setLight(sun, light);
    }

    if (!options.shadows || shift || shadowsRefused) {
        return;
    }

    shadowsRefused = true;
    if (SunShift3D::find(camera, sunDirection)) {
        core::Log::warning("A model atlas casts no shadows, since the shadow of one of its models needs more room than this device draws. Give the model a smaller \"scale\", or the atlas a smaller \"unitsPerMeter\" or \"resolution\".");
    } else {
        core::Log::warning("A model atlas casts no shadows while its sun shines nearly across its view. Turn the direction of the sun toward the models as the atlas sees them, or away from them.");
    }
}

// The highest pictures take their places first, so pictures of one height share their rows.
void ModelAtlas3D::placeAll() {
    std::vector<Entry*> placed;
    for (const auto& [key, entry] : entries) {
        entry->shown = entry->shown || entry->page->cells->isDrawn(entry->cell);
        placed.push_back(entry.get());
    }

    std::ranges::sort(placed, [](const Entry* first, const Entry* second) { return std::pair(second->height, first->holder.getKey()) < std::pair(first->height, second->holder.getKey()); });
    for (const std::unique_ptr<Page>& page : pages) {
        page->reset();
    }

    for (Entry* entry : placed) {
        entry->page = nullptr;
        take(*entry);
    }

    prunePages();
}

math::Vec2 ModelAtlas3D::measurePicture(const Entry& entry, float pixelsPerUnit) const {
    const int largest = engine.getGraphics().getMaxTextureSize() - Page::kCorner - 2 * Page::kBorder;
    const math::Vec2 size{std::max(1.0F, std::ceil(entry.width * pixelsPerUnit)), std::max(1.0F, std::ceil(entry.height * pixelsPerUnit))};
    if (std::max(size.x, size.y) > static_cast<float>(largest)) {
        throw std::invalid_argument(std::format("The picture of the model \"{}\" takes {} by {} pixels, and this device draws at most {} on each side. Give the model a smaller \"scale\", \"width\" and \"height\", or the atlas a smaller \"unitsPerMeter\" or \"resolution\".", entry.model.getFile(), size.x, size.y, largest));
    }

    return size;
}

void ModelAtlas3D::take(Entry& entry) {
    const math::Vec2 size = measurePicture(entry, density);
    const int width = static_cast<int>(size.x) + 2 * Page::kBorder;
    const int height = static_cast<int>(size.y) + 2 * Page::kBorder;
    entry.margins = shift ? measureMargins(entry, *shift, turnRoom) : Margins{};
    const int roomWidth = width + entry.margins.left + entry.margins.right;
    const int roomHeight = height + entry.margins.top + entry.margins.bottom;
    std::optional<math::Vec2> corner;
    for (const std::unique_ptr<Page>& page : pages) {
        corner = page->shelves.take(roomWidth, roomHeight);
        if (corner) {
            entry.page = page.get();
            break;
        }
    }

    if (!corner) {
        entry.page = &addPage(std::min(std::max({roomWidth, roomHeight + Page::kCorner, options.pageSize}), engine.getGraphics().getMaxTextureSize()));
        corner = entry.page->shelves.take(roomWidth, roomHeight);
    }

    entry.room = {corner->x, corner->y, static_cast<float>(roomWidth), static_cast<float>(roomHeight)};
    const math::Rect2D area{corner->x + static_cast<float>(entry.margins.left), corner->y + static_cast<float>(entry.margins.top), static_cast<float>(width), static_cast<float>(height)};
    constexpr auto border = static_cast<float>(Page::kBorder);
    entry.cell = entry.page->cells->add(area);
    ++entry.page->count;
    const math::Rect2D source{area.x + border, area.y + border, area.width - 2.0F * border, area.height - 2.0F * border};
    const float pixelsPerMeter = options.unitsPerMeter * density;
    entry.origin = {source.x + source.width * 0.5F, source.y + source.height * 0.5F + entry.middle * pixelsPerMeter};
    entry.sprite = {
        .source = source,
        .width = source.width / density,
        .height = source.height / density,
        .pivotX = 0.5F,
        .pivotY = (entry.origin.y - source.y) / source.height,
    };

    stand(entry);
    entry.holder.setScale({entry.scale, entry.scale, entry.scale});
}

// The origins of the models stand on one plane, across the view or for shadows across the sun, as far apart in the view as their pictures lie in the page.
void ModelAtlas3D::stand(Entry& entry) const {
    const math::Vec2 place = math::Vec2{entry.origin.x, -entry.origin.y} / (options.unitsPerMeter * density);
    entry.depth = shift ? shift->getDepth(place) : 0.0F;
    entry.holder.setPosition(camera.getRight() * place.x + camera.getUp() * place.y + camera.getForward() * entry.depth);
}

void ModelAtlas3D::give(Entry& entry) {
    if (entry.page == nullptr) {
        return;
    }

    entry.page->shelves.give(entry.room);
    entry.page->cells->remove(entry.cell);
    --entry.page->count;
    entry.page = nullptr;
}

ModelAtlas3D::Page& ModelAtlas3D::addPage(int side) {
    pages.push_back(std::make_unique<Page>(engine.getGraphics().createRenderTarget(side, side, {.filter = graphics::Texture::Filter::Linear}, {.announcesLoss = false}), side));
    return *pages.back();
}

// One page stays for an atlas without models, so an atlas whose models come and go keeps its texture.
void ModelAtlas3D::prunePages() {
    const bool holdsModels = std::ranges::any_of(pages, [](const std::unique_ptr<Page>& page) { return page->count > 0; });
    if (holdsModels) {
        std::erase_if(pages, [](const std::unique_ptr<Page>& page) { return page->count == 0; });
    } else if (pages.size() > 1) {
        pages.erase(pages.begin() + 1, pages.end());
    }
}

bool ModelAtlas3D::isDrawing() const noexcept {
    return std::ranges::any_of(entries, [](const auto& held) { return !held.second->page->cells->isDrawn(held.second->cell); });
}

void ModelAtlas3D::draw() {
    if (!world || entries.empty()) {
        return;
    }

    float reach = 0.0F;
    float nearest = std::numeric_limits<float>::max();
    float farthest = std::numeric_limits<float>::lowest();
    for (const auto& [key, entry] : entries) {
        nearest = std::min(nearest, entry->depth);
        farthest = std::max(farthest, entry->depth);
        const float height = std::max(std::abs(entry->reach.top), std::abs(entry->reach.bottom));
        reach = std::max(reach, std::sqrt(entry->reach.radius * entry->reach.radius + height * height) * entry->scale);
    }

    // The planes of the camera leave twice the reach of the largest model to a pose that code moves farther than the clips do.
    camera.nearPlane = reach;
    camera.farPlane = reach * 5.0F + farthest - nearest;
    assignCells();
    for (const std::unique_ptr<Page>& page : pages) {
        drawPage(*page, reach * 3.0F - nearest);
    }
}

void ModelAtlas3D::assignCells() {
    for (const std::unique_ptr<Page>& page : pages) {
        page->cells->clearInstances();
    }

    const RenderWorld3D::Instances instances = renderWorld->getInstances();
    for (std::size_t place = 0; place < instances.slots.size(); ++place) {
        std::optional<nodes3d::Node3D> node = graphics.findNode(*renderWorld, {.slot = instances.slots[place], .generation = instances.generations[place]});
        if (!node) {
            continue;
        }

        for (nodes3d::Node3D parent = node->getParent(); parent.isValid(); parent = node->getParent()) {
            node = parent;
        }

        if (const auto found = entries.find(node->getKey()); found != entries.end()) {
            found->second->page->cells->addInstance(instances.slots[place], found->second->cell);
        }
    }
}

void ModelAtlas3D::drawPage(Page& page, float distance) {
    Renderer3D& renderer = engine.getService<Renderer3D>();
    renderer.findChangedCells(*renderWorld, *page.cells);
    if (page.cells->collectChanged().empty()) {
        return;
    }

    const math::Rect2D changed = page.cells->getChangedArea();
    const int width = page.width.fit(static_cast<int>(changed.width), page.side);
    const int height = page.height.fit(static_cast<int>(changed.height), page.side);
    const math::Rect2D area{std::min(changed.x, static_cast<float>(page.side - width)), std::min(changed.y, static_cast<float>(page.side - height)), static_cast<float>(width), static_cast<float>(height)};
    const float pixelsPerMeter = options.unitsPerMeter * density;
    const math::Vec2 center = area.getCenter();
    camera.orthographicSize = area.height / pixelsPerMeter;
    camera.position = (camera.getRight() * center.x - camera.getUp() * center.y) / pixelsPerMeter - camera.getForward() * distance;
    static_cast<void>(renderer.renderCells(renderWorld, camera, page.cells, area));
}

} // namespace haylen::graphics3d
