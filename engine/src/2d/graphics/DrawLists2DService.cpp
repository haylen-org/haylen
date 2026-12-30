#include "2d/graphics/DrawLists2DService.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "2d/graphics/Materials2DService.hpp"
#include "2d/graphics/Paths2DService.hpp"
#include "2d/graphics/PolygonShapes2DService.hpp"
#include "2d/graphics/StrokeBuilder2D.hpp"
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/Mesh2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "haylen/text/Alignment.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::graphics2d {

void DrawLists2DService::stop() noexcept {
    lists.clear();
    engine = nullptr;
}

const DrawList2D& DrawLists2DService::getClosed(HaylenHandle list) {
    return getClosed(*require(list));
}

const DrawList2D& DrawLists2DService::getClosed(const List& list) {
    if (list.clips != 0 || list.fades != 0 || list.filters != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A draw list left a clip, a fade or a filter open. End each one with \"popClip\", \"popFade\" or \"popFilter\" before the list draws.");
    }

    return list.draws;
}

std::shared_ptr<const DrawLists2DService::List> DrawLists2DService::share(HaylenHandle list) {
    return require(list);
}

// The lists whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle DrawLists2DService::create(HaylenOwner owner, const DrawLists2DClient::Options& options) {
    std::erase_if(lists, [](const auto& entry) { return entry.second->owner.isEnded(); });
    auto made = std::make_shared<List>(List{.owner = core::Owners(engine->getKernel()).toLifetime(owner)});
    made->draws.reserve(options.capacity);
    const HaylenHandle handle = next++;
    lists.emplace(handle, std::move(made));
    return handle;
}

void DrawLists2DService::release(HaylenHandle list) {
    static_cast<void>(require(list));
    lists.erase(list);
}

void DrawLists2DService::clear(HaylenHandle list) {
    List& found = change(list);
    found.draws.clear();
    found.clips = 0;
    found.fades = 0;
    found.filters = 0;
}

void DrawLists2DService::addShape(HaylenHandle list, const DrawLists2DClient::Shape& shape) {
    List& found = change(list);
    const Shape2D converted = toShape(shape);
    const graphics::BlendMode::Type blend = core::ContractEnums::convert<graphics::BlendMode::Type>(shape.blend, "blend");
    const Material2D material = materials->get(shape.material);

    DrawList2D::Shape& recorded = found.draws.add<DrawList2D::Shape>();
    recorded.shape = converted;
    recorded.blend = blend;
    recorded.material = material;
}

void DrawLists2DService::addGlass(HaylenHandle list, const DrawLists2DClient::Shape& shape, const DrawLists2DClient::Glass& glass) {
    List& found = change(list);
    const Shape2D converted = toShape(shape);
    const Filter2D::ColorMatrix colors = toMatrix(glass.colors);
    std::optional<BlurMap2D> blurMap = toBlurMap(glass.blurMap);
    const graphics::BlendMode::Type blend = core::ContractEnums::convert<graphics::BlendMode::Type>(shape.blend, "blend");
    const Material2D material = materials->get(shape.material);

    DrawList2D::Glass& recorded = found.draws.add<DrawList2D::Glass>();
    recorded.shape = converted;
    recorded.glass = {.blur = glass.blur, .blurMap = std::move(blurMap), .saturation = glass.saturation, .brightness = glass.brightness, .colors = colors, .tint = glass.tint, .rim = glass.rim, .rimWidth = glass.rimWidth, .refraction = glass.refraction};
    recorded.blend = blend;
    recorded.material = material;
}

void DrawLists2DService::addBox(HaylenHandle list, math::Rect2D rect, const DrawLists2DClient::Box& box) {
    List& found = change(list);
    Box2D converted = toBox(box);

    DrawList2D::Box& recorded = found.draws.add<DrawList2D::Box>();
    recorded.rect = rect;
    recorded.box = std::move(converted);
}

void DrawLists2DService::addPolygon(HaylenHandle list, std::span<const HaylenVec2> points, math::Color color) {
    List& found = change(list);
    if (points.size() < 3) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A polygon of a draw list needs at least 3 points.");
    }

    DrawList2D::Polygon& recorded = found.draws.add<DrawList2D::Polygon>();
    copyPoints(points, recorded.points);
    recorded.color = color;
}

void DrawLists2DService::addPolyline(HaylenHandle list, std::span<const HaylenVec2> points, const DrawLists2DClient::Line& line) {
    List& found = change(list);
    if (points.size() < 2) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A line of a draw list needs at least 2 points.");
    }

    const Stroke2D::Join join = core::ContractEnums::convert<Stroke2D::Join>(line.join, "join");
    const Stroke2D::Cap cap = core::ContractEnums::convert<Stroke2D::Cap>(line.cap, "cap");

    DrawList2D::Polyline& recorded = found.draws.add<DrawList2D::Polyline>();
    copyPoints(points, recorded.points);
    recorded.width = line.width;
    recorded.color = line.color;
    recorded.join = join;
    recorded.cap = cap;
    recorded.closed = line.closed;
}

void DrawLists2DService::addPathFill(HaylenHandle list, HaylenHandle path, const DrawLists2DClient::PathFill& fill) {
    List& found = change(list);
    const std::shared_ptr<Path2D>& shown = paths->getPath(path);
    const auto rule = core::ContractEnums::convert<math::Polygon2D::FillRule>(fill.fillRule, "fill rule");
    const graphics::Texture texture = getTexture(fill.texture);
    const graphics::BlendMode::Type blend = toBlend(fill.blend, texture);
    const Material2D material = materials->get(fill.material);

    DrawList2D::PathFill& recorded = found.draws.add<DrawList2D::PathFill>();
    recorded.path = shown;
    recorded.fill = {.color = toColor(fill.color, fill.blend, blend), .rule = rule, .texture = texture};
    recorded.transform = math::Transform2D::compose(fill.position, fill.rotation, fill.scale);
    recorded.blend = blend;
    recorded.material = material;
}

void DrawLists2DService::addPathStroke(HaylenHandle list, HaylenHandle path, const DrawLists2DClient::PathStroke& stroke) {
    List& found = change(list);
    const std::shared_ptr<Path2D>& shown = paths->getPath(path);
    const graphics::Texture texture = getTexture(stroke.texture);
    const graphics::BlendMode::Type blend = toBlend(stroke.blend, texture);
    const Material2D material = materials->get(stroke.material);
    Stroke2D look{
        .width = stroke.width,
        .color = toColor(stroke.color, stroke.blend, blend),
        .join = core::ContractEnums::convert<Stroke2D::Join>(stroke.join, "join"),
        .cap = core::ContractEnums::convert<Stroke2D::Cap>(stroke.cap, "cap"),
        .texture = texture,
        .textureMode = core::ContractEnums::convert<Stroke2D::TextureMode>(stroke.textureMode, "texture mode"),
        .textureLength = stroke.textureLength,
        .dashes = stroke.dashes,
        .dashOffset = stroke.dashOffset,
    };
    if (stroke.miterLimit != 0.0F) {
        look.miterLimit = stroke.miterLimit;
    }

    core::ContractError::asInvalidResult([&look] { StrokeBuilder2D::validate({}, look); });

    // The span of the dashes ends with the call, so the command keeps the lengths themselves.
    look.dashes = {};
    DrawList2D::PathStroke& recorded = found.draws.add<DrawList2D::PathStroke>();
    recorded.path = shown;
    recorded.stroke = look;
    recorded.dashes.assign(stroke.dashes.begin(), stroke.dashes.end());
    recorded.transform = math::Transform2D::compose(stroke.position, stroke.rotation, stroke.scale);
    recorded.blend = blend;
    recorded.material = material;
}

// The text lays out once as the list records it, through the family of its name in the font library of the text plugin, so the list draws it every frame without laying it out again.
void DrawLists2DService::addText(HaylenHandle list, std::string_view content, const DrawLists2DClient::Text& text) {
    List& found = change(list);
    std::shared_ptr<text::FontFamily> family = findFamily(text.family);
    const text::Style style = toStyle(text);
    std::shared_ptr<const text::Layout> layout = family->layout(content, style);

    DrawList2D::Text& recorded = found.draws.add<DrawList2D::Text>();
    recorded.layout = std::move(layout);
    recorded.family = std::move(family);
    recorded.content.assign(content);
    recorded.position = text.position;
    recorded.style = style;
    recorded.colors.clear();
}

math::Vec2 DrawLists2DService::measureText(std::string_view content, const DrawLists2DClient::Text& text) {
    return findFamily(text.family)->layout(content, toStyle(text))->size;
}

void DrawLists2DService::addImage(HaylenHandle list, HaylenHandle texture, const DrawLists2DClient::Image& image) {
    List& found = change(list);
    const graphics::Texture drawn = graphics::ContractTextures::getTexture(*engine, texture);
    const Material2D material = materials->get(image.material);
    const graphics::Texture normalMap = getTexture(image.normalMap);

    DrawList2D::Image& recorded = found.draws.add<DrawList2D::Image>();
    recorded.texture = drawn;
    recorded.area = image.area;
    recorded.source = image.source;
    recorded.tint = image.tint;
    recorded.material = material;
    recorded.normalMap = normalMap;
}

void DrawLists2DService::addMesh(HaylenHandle list, HaylenHandle texture, const DrawLists2DClient::Mesh& mesh) {
    List& found = change(list);
    checkMesh(mesh);
    const graphics::Texture drawn = getTexture(texture);
    const graphics::BlendMode::Type blend = toBlend(mesh.blend, drawn);
    const Material2D material = materials->get(mesh.material);
    const graphics::Texture normalMap = getTexture(mesh.normalMap);

    DrawList2D::Mesh& recorded = found.draws.add<DrawList2D::Mesh>();
    recorded.texture = drawn;
    recorded.blend = blend;
    recorded.fadeEdges = !mesh.hardEdges;
    recorded.material = material;
    recorded.normalMap = normalMap;
    recorded.indices.assign(mesh.indices.begin(), mesh.indices.end());
    recorded.vertices.clear();
    for (std::size_t index = 0; index < mesh.points.size(); ++index) {
        const math::Color color = (mesh.colors.empty() ? math::Color::white() : core::ContractValues::fromC(mesh.colors[index])) * mesh.tint;
        recorded.vertices.push_back({
            .position = core::ContractValues::fromC(mesh.points[index]),
            .uv = mesh.coordinates.empty() ? math::Vec2{} : core::ContractValues::fromC(mesh.coordinates[index]),
            .color = toColor(color, mesh.blend, blend),
        });
    }
}

void DrawLists2DService::addStream(HaylenHandle list, const DrawLists2DClient::Stream& stream) {
    List& found = change(list);
    const graphics::Texture texture = getStream(stream.plugin, stream.name);

    DrawList2D::Image& recorded = found.draws.add<DrawList2D::Image>();
    recorded.texture = texture;
    recorded.area = stream.area;
    recorded.source = stream.source;
    recorded.tint = stream.tint;
    recorded.material = {};
    recorded.normalMap = {};
}

void DrawLists2DService::pushClip(HaylenHandle list, math::Rect2D rect, float radius) {
    List& found = change(list);
    DrawList2D::PushClip& recorded = found.draws.add<DrawList2D::PushClip>();
    recorded.rect = rect;
    recorded.radius = radius;
    ++found.clips;
}

void DrawLists2DService::popClip(HaylenHandle list) {
    List& found = change(list);
    close(found.clips, "pushClip", "popClip");
    static_cast<void>(found.draws.add<DrawList2D::PopClip>());
}

void DrawLists2DService::pushFade(HaylenHandle list, const DrawLists2DClient::Fade& fade) {
    List& found = change(list);
    DrawList2D::PushFade& recorded = found.draws.add<DrawList2D::PushFade>();
    recorded.rect = fade.rect;
    recorded.fade = {.length = fade.length, .left = fade.left, .top = fade.top, .right = fade.right, .bottom = fade.bottom};
    ++found.fades;
}

void DrawLists2DService::popFade(HaylenHandle list) {
    List& found = change(list);
    close(found.fades, "pushFade", "popFade");
    static_cast<void>(found.draws.add<DrawList2D::PopFade>());
}

void DrawLists2DService::pushFilter(HaylenHandle list, std::span<const float> colors) {
    List& found = change(list);
    if (colors.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A filter of a draw list needs its color matrix of 20 numbers.");
    }

    const Filter2D::ColorMatrix matrix = toMatrix(colors);
    found.draws.add<DrawList2D::PushFilter>().colors = matrix;
    ++found.filters;
}

void DrawLists2DService::popFilter(HaylenHandle list) {
    List& found = change(list);
    close(found.filters, "pushFilter", "popFilter");
    static_cast<void>(found.draws.add<DrawList2D::PopFilter>());
}

graphics::Texture DrawLists2DService::getTexture(HaylenHandle texture) const {
    return texture == 0 ? graphics::Texture{} : graphics::ContractTextures::getTexture(*engine, texture);
}

graphics::BlendMode::Type DrawLists2DService::toBlend(DrawLists2DClient::Blend blend, const graphics::Texture& texture) {
    const auto named = core::ContractEnums::convert<graphics::BlendMode::Type>(blend, "blend");
    const bool premultiplied = texture.isValid() && texture.getResource()->isPremultiplied();
    return premultiplied && named == graphics::BlendMode::Type::Alpha ? graphics::BlendMode::Type::Premultiplied : named;
}

math::Color DrawLists2DService::toColor(math::Color color, DrawLists2DClient::Blend named, graphics::BlendMode::Type taken) noexcept {
    const bool turned = named == DrawLists2DClient::Blend::Alpha && taken == graphics::BlendMode::Type::Premultiplied;
    return turned ? color.getPremultiplied() : color;
}

const std::shared_ptr<DrawLists2DService::List>& DrawLists2DService::require(HaylenHandle list) {
    const auto found = lists.find(list);
    if (found == lists.end() || found->second->owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The draw list {} was released or its owner ended.", list));
    }

    return found->second;
}

DrawLists2DService::List& DrawLists2DService::change(HaylenHandle list) {
    List& found = *require(list);
    ++found.revision;
    return found;
}

void DrawLists2DService::close(std::uint32_t& open, std::string_view push, std::string_view pop) {
    if (open == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The draw list has nothing for \"{}\" to end. Call \"{}\" once for each \"{}\".", pop, pop, push));
    }

    --open;
}

std::shared_ptr<text::FontFamily> DrawLists2DService::findFamily(std::string_view name) const {
    text::FontLibrary* library = engine->findService<text::FontLibrary>();
    if (library == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This app leaves out the text plugin \"haylen.text\", so a draw list draws no text.");
    }

    std::shared_ptr<text::FontFamily> family = library->findFamily(name);
    if (!family) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("No font family is named \"{}\". Name \"default\", \"monospace\" or a family that the app or a plugin added.", name));
    }

    return family;
}

text::Style DrawLists2DService::toStyle(const DrawLists2DClient::Text& text) {
    if (!(text.size > 0.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The size of a text of a draw list must be above 0.");
    }

    text::Style style;
    style.size = text.size;
    style.color = text.color;
    style.outlineWidth = text.outlineWidth;
    style.outlineColor = text.outlineColor;
    style.align = core::ContractEnums::convert<text::Alignment>(text.align, "text alignment");
    style.maxWidth = text.maxWidth;
    style.lineSpacing = text.lineSpacing > 0.0F ? text.lineSpacing : style.lineSpacing;
    style.anchor = text.anchor;
    style.rotation = text.rotation;
    style.bold = text.bold;
    style.italic = text.italic;
    style.underline = text.underline;
    style.strike = text.strike;
    style.language = text.language;
    if (text.shadow) {
        style.shadowOffset = text.shadowOffset;
        style.shadowColor = text.shadowColor;
        style.shadowBlur = text.shadowBlur;
    }

    return style;
}

graphics::Texture DrawLists2DService::getStream(std::string_view plugin, std::string_view name) const {
    platform::PlatformPlugin* platform = engine->findService<platform::PlatformPlugin>();
    if (platform == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This app leaves out the platform plugin \"haylen.platform\", so a draw list draws no video stream.");
    }

    std::shared_ptr<platform::VideoStream> opened = platform->getStreams().findVideo(plugin, name);
    if (!opened) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The plugin \"{}\" opened no video stream named \"{}\". Open it in the native part of the plugin before a draw list draws it.", plugin, name));
    }

    platform->watch(*engine, opened);
    return opened->getExternalTexture()->getTexture(engine->getGraphics());
}

std::optional<BlurMap2D> DrawLists2DService::toBlurMap(const DrawLists2DClient::BlurMap& map) const {
    if (map.stops.empty()) {
        return std::nullopt;
    }

    if (map.stops.size() > BlurMap2D::kMaxStops) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A progressive blur of a draw list takes up to {} stops, not {}.", BlurMap2D::kMaxStops, map.stops.size()));
    }

    BlurMap2D converted{
        .kind = core::ContractEnums::convert<BlurMap2D::Kind>(map.kind, "blur kind"),
        .edge = core::ContractEnums::convert<BlurMap2D::Edge>(map.edge, "blur edge"),
        .from = map.from,
        .to = map.to,
        .center = map.center,
        .reach = map.reach,
        .stopCount = map.stops.size(),
    };
    for (std::size_t index = 0; index < map.stops.size(); ++index) {
        const DrawLists2DClient::BlurStop stop = DrawLists2DClient::BlurStop::fromC(map.stops[index]);
        converted.stops[index] = {.offset = stop.offset, .radius = stop.radius};
    }

    try {
        converted.check();
    } catch (const std::invalid_argument& problem) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, problem.what());
    }

    if (converted.kind == BlurMap2D::Kind::Map) {
        converted.image = getStream(map.plugin, map.stream);
    }

    return converted;
}

Shape2D DrawLists2DService::toShape(const DrawLists2DClient::Shape& shape) const {
    return {
        .kind = core::ContractEnums::convert<Shape2D::Kind>(shape.kind, "shape kind"),
        .bounds = shape.bounds,
        .polygon = polygons->getShape(shape.polygon),
        .radii = {shape.radii.x, shape.radii.y, shape.radii.z, shape.radii.w},
        .rotation = shape.rotation,
        .startAngle = shape.startAngle,
        .sweep = shape.polygon == 0 ? shape.sweep : math::Math::kTau,
        .color = shape.color,
        .borderWidth = shape.borderWidth,
        .borderColor = shape.borderColor,
        .softness = shape.softness,
    };
}

// The exponent shapes only superellipse corners, so the other shapes keep the default one.
Box2D DrawLists2DService::toBox(const DrawLists2DClient::Box& box) const {
    const Box2D::CornerShape corner = core::ContractEnums::convert<Box2D::CornerShape>(box.corner, "corner shape");
    const bool superellipse = corner == Box2D::CornerShape::Superellipse;
    if (superellipse && !(box.exponent >= Box2D::kMinExponent && box.exponent <= Box2D::kMaxExponent)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The exponent of the superellipse corners of a box must be from {} to {}.", Box2D::kMinExponent, Box2D::kMaxExponent));
    }

    const float exponent = superellipse ? box.exponent : Box2D::kDefaultExponent;
    const std::array<float, 4> radii{box.radii.x, box.radii.y, box.radii.z, box.radii.w};
    const std::array<float, 4> widths{box.borderWidths.x, box.borderWidths.y, box.borderWidths.z, box.borderWidths.w};

    Box2D converted;
    converted.background.color = box.color;
    converted.polygon = polygons->getShape(box.polygon);
    for (std::size_t index = 0; index < converted.corners.size(); ++index) {
        converted.corners[index] = {.radius = {radii[index], radii[index]}, .shape = corner, .exponent = exponent};
        converted.border.sides[index] = {.width = widths[index], .color = box.borderColor};
    }

    converted.border.style = core::ContractEnums::convert<Box2D::BorderStyle>(box.borderStyle, "border style");
    converted.border.align = core::ContractEnums::convert<Box2D::BorderAlign>(box.borderAlign, "border alignment");
    converted.border.dash = box.dash;
    converted.border.gap = box.gap;
    converted.outline = {.width = box.outlineWidth, .color = box.outlineColor, .offset = box.outlineOffset};
    converted.shadows.reserve(box.shadows.size());
    for (const HaylenGraphics2DDrawLists2DShadow& item : box.shadows) {
        const DrawLists2DClient::Shadow shadow = DrawLists2DClient::Shadow::fromC(item);
        converted.shadows.push_back({.offset = shadow.offset, .blur = shadow.blur, .spread = shadow.spread, .color = shadow.color, .inset = shadow.inset});
    }

    return converted;
}

// An empty list keeps the colors, and any other list holds the four rows of five numbers of the matrix.
Filter2D::ColorMatrix DrawLists2DService::toMatrix(std::span<const float> colors) {
    Filter2D::ColorMatrix matrix;
    if (colors.empty()) {
        return matrix;
    }

    if (colors.size() != matrix.values.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A color matrix of a draw list holds {} numbers, four rows of five, not {}.", matrix.values.size(), colors.size()));
    }

    std::ranges::copy(colors, matrix.values.begin());
    return matrix;
}

void DrawLists2DService::checkMesh(const DrawLists2DClient::Mesh& mesh) {
    const std::size_t count = mesh.points.size();
    if (!mesh.coordinates.empty() && mesh.coordinates.size() != count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A mesh of a draw list needs one coordinate for each of its {} points, not {}.", count, mesh.coordinates.size()));
    }

    if (!mesh.colors.empty() && mesh.colors.size() != count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A mesh of a draw list needs one color for each of its {} points, not {}.", count, mesh.colors.size()));
    }

    try {
        Mesh2D::checkIndices(count, mesh.indices);
    } catch (const std::invalid_argument& problem) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, problem.what());
    }
}

void DrawLists2DService::copyPoints(std::span<const HaylenVec2> points, std::vector<math::Vec2>& target) {
    target.clear();
    for (const HaylenVec2& point : points) {
        target.push_back(core::ContractValues::fromC(point));
    }
}

} // namespace haylen::graphics2d
