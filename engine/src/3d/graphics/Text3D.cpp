#include "haylen/3d/graphics/Text3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "3d/graphics/BillboardInstance3D.hpp"
#include "3d/graphics/BillboardKit3D.hpp"
#include "3d/graphics/TextMesher3D.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/Layout.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

struct Text3D::State {
    // The outline of letters under more contrast, as a share of their size, wide enough to part them from any ground and thin enough to keep them open.
    static constexpr float kContrastOutline = 0.08F;

    State(std::shared_ptr<BillboardKit3D> sharedKit, std::shared_ptr<text::FontFamily> defaultFamily);

    // The layout of this moment, with whether it is another one than the mesh shows, which the frame of a rich text counts and a plain text tells by the layout it holds.
    [[nodiscard]] const text::Layout& takeLayout(bool& changed);
    void buildMesh(const text::Layout& layout);
    [[nodiscard]] bool fitsMesh() const;

    // The units of a pixel of the text, which grow with the text size of the system for a text of a screen size that follows it.
    [[nodiscard]] float getPixelSize() const noexcept;

    // Whether the letters stand out by outlines of their own, whose mesh then holds the color of the text, so the outlines keep theirs.
    [[nodiscard]] bool isContrasting() const noexcept {
        return options.followsContrast && kit->isHighContrast();
    }

    std::shared_ptr<BillboardKit3D> kit;
    std::shared_ptr<text::FontFamily> family;
    Options options;
    TextMesher3D mesher;
    std::shared_ptr<const text::Layout> laid;
    std::uint64_t richRevision = 0;
    std::uint64_t readingRevision = 0;
    Mesh3D mesh;

    // The block of the text of the mesh around its anchor, in the units of the mesh with `y` up.
    math::Rect2D block{};
    std::vector<std::uint32_t> indices;
    std::vector<TextMesher3D::Batch> batches;
    std::vector<std::shared_ptr<const Material3D>> materials;
    std::vector<Material3D> shownMaterials;
    BillboardInstance3D instance;

    // Whether the vertices, and whether only the instance, no longer match the options.
    bool reshaped = true;
    bool moved = true;
};

Text3D::State::State(std::shared_ptr<BillboardKit3D> sharedKit, std::shared_ptr<text::FontFamily> defaultFamily) : kit(std::move(sharedKit)), family(std::move(defaultFamily)), mesher([held = kit](const graphics::VectorImage& image) { return held->getPicture(image); }) {}

float Text3D::State::getPixelSize() const noexcept {
    const float pixel = options.billboard.getPixelSize();
    if (!options.billboard.screenSize || !options.followsTextScale) {
        return pixel;
    }

    const platform::TextCurve& curve = kit->getTextCurve();
    const float size = options.style.size;
    return options.richText || size <= 0.0F ? pixel * curve.getFactor() : pixel * curve.apply(platform::TextCurve::Family::Body, size) / size;
}

const text::Layout& Text3D::State::takeLayout(bool& changed) {
    if (options.richText) {
        const text::Layout& frame = options.richText->getFrame();
        changed = richRevision != options.richText->getFrameRevision();
        richRevision = options.richText->getFrameRevision();
        laid.reset();
        return frame;
    }

    const std::shared_ptr<text::FontFamily>& drawn = options.family ? options.family : family;
    std::shared_ptr<const text::Layout> next = drawn->layout(options.text, options.style);
    changed = next != laid;
    laid = std::move(next);
    return *laid;
}

// A mesh takes the vertices of another text in place while its triangles and its batches stay the same, as those of a text that moves or fades do.
bool Text3D::State::fitsMesh() const {
    return mesh.isValid() && mesh.getVertexCount() == mesher.getData().getVertexCount() && std::ranges::equal(batches, mesher.getBatches()) && indices == mesher.getData().indices;
}

// The material of a text keeps the page of its font, and probes, impostors and captures keep what they saw of it, so its glyphs take their final images at once.
void Text3D::State::buildMesh(const text::Layout& layout) {
    layout.syncFonts(true);
    const TextMesher3D::Placement placement{.pixelSize = getPixelSize(), .anchor = options.anchor, .path = options.path ? &*options.path : nullptr, .contrastOutline = isContrasting() ? kContrastOutline : 0.0F, .tint = isContrasting() ? options.color.withAlpha(1.0F) : math::Color::white()};
    if (options.richText) {
        mesher.buildRichText(layout, placement);
    } else {
        mesher.buildText(layout, options.style, options.colors, placement);
    }

    const math::Vec2 size = layout.size * placement.pixelSize;
    block = {-options.anchor.x * size.x, (options.anchor.y - 1.0F) * size.y, size.x, size.y};

    // The next materials join before the old ones leave, so a material that both share stays.
    std::vector<std::shared_ptr<const Material3D>> next;
    next.reserve(mesher.getBatches().size());
    for (const TextMesher3D::Batch& batch : mesher.getBatches()) {
        next.push_back(kit->getTextMaterial(options.billboard, batch.look));
    }

    materials = std::move(next);
    shownMaterials.clear();
    std::ranges::transform(materials, std::back_inserter(shownMaterials), [](const std::shared_ptr<const Material3D>& material) { return *material; });
    if (mesher.getBatches().empty()) {
        mesh = {};
        indices.clear();
        batches.clear();
        return;
    }

    if (fitsMesh()) {
        kit->updateMesh(mesh, mesher.getData());
    } else {
        mesh = kit->createMesh(mesher.getData());
        indices = mesher.getData().indices;
        batches.assign(mesher.getBatches().begin(), mesher.getBatches().end());
    }

    const math::Box3D box = mesher.getBox();
    mesh.setBounds(options.billboard.isTurning() ? Billboard3D::getTurningBounds(box) : box);
}

Text3D::Text3D(std::shared_ptr<BillboardKit3D> sharedKit, std::shared_ptr<text::FontFamily> defaultFamily, Options value) : state(std::make_unique<State>(std::move(sharedKit), std::move(defaultFamily))) {
    check(value);
    state->options = std::move(value);
}

Text3D::~Text3D() = default;

const Text3D::Options& Text3D::getOptions() const noexcept {
    return state->options;
}

void Text3D::check(const Options& value) {
    const text::Style& style = value.style;
    if (style.anchor != math::Vec2{} || style.rotation != 0.0F || style.scale != math::Vec2{1.0F, 1.0F} || style.pixelSnap) {
        throw std::invalid_argument("The style of a text of 3D takes no anchor, rotation, scale or pixel snap. Use the anchor and the transform of the text instead.");
    }

    if (value.path && value.billboard.isTurning()) {
        throw std::invalid_argument("A text along a path stays on its curve, so it faces no camera and keeps no size on the screen.");
    }

    text::ColorRun::check(value.colors);
    if (!value.anchor.isFinite()) {
        throw std::invalid_argument("The anchor of a text of 3D must be finite.");
    }

    value.billboard.check();
    math::ColorCheck::check(value.color, "color", "a text of 3D");
    checkColors(style, value.colors);
    RenderWorld3D::checkTransform(value.transform);
}

void Text3D::checkColors(const text::Style& style, std::span<const text::ColorRun> runs) {
    constexpr std::string_view kOwner = "the style of a text of 3D";
    math::ColorCheck::check(style.color, "color", kOwner);
    math::ColorCheck::check(style.outlineColor, "outlineColor", kOwner);
    math::ColorCheck::check(style.shadowColor, "shadowColor", kOwner);
    for (const text::ColorRun& run : runs) {
        math::ColorCheck::check(std::span(&run.color, 1), "colors", kOwner);
    }
}

void Text3D::setOptions(Options value) {
    check(value);
    state->options = std::move(value);
    state->reshaped = true;
}

void Text3D::setText(std::string value) {
    state->options.text = std::move(value);
}

void Text3D::setTransform(const math::Mat4& value) {
    RenderWorld3D::checkTransform(value);
    state->options.transform = value;
    state->moved = true;
}

void Text3D::setColor(math::Color value) {
    math::ColorCheck::check(value, "color", "a text of 3D");
    const bool faded = value.withAlpha(1.0F) == state->options.color.withAlpha(1.0F);
    state->reshaped = state->reshaped || (state->isContrasting() && !faded);
    state->options.color = value;
    state->moved = true;
}

math::Vec2 Text3D::getSize() {
    const Options& options = state->options;
    const math::Vec2 pixels = options.richText ? options.richText->getSize() : (options.family ? options.family : state->family)->measure(options.text, options.style);
    return pixels * state->getPixelSize();
}

// Asking for the layout again costs one look into the cache of the family, which hands another one once a font of the system or a changed font file arrives.
void Text3D::prepare(RenderWorld3D& world) {
    State& current = *state;
    if (!current.kit->isRunning() || !current.options.billboard.visible) {
        current.instance.remove(world);
        current.moved = true;
        return;
    }

    bool changed = false;
    const text::Layout& layout = current.takeLayout(changed);
    const bool read = current.readingRevision != current.kit->getReadingRevision();
    current.readingRevision = current.kit->getReadingRevision();
    const bool built = changed || read || current.reshaped;
    if (built) {
        current.buildMesh(layout);
        current.reshaped = false;
    }

    if (!built && !current.moved) {
        return;
    }

    current.moved = false;
    if (!current.mesh.isValid()) {
        current.instance.remove(world);
        return;
    }

    RenderWorld3D::InstanceOptions shown;
    shown.mesh = current.mesh;
    shown.transform = current.options.transform;
    shown.tint = current.isContrasting() ? math::Color::white().withAlpha(current.options.color.a) : current.options.color;
    current.instance.show(world, current.options.billboard, current.shownMaterials, std::move(shown));
}

bool Text3D::owns(MeshInstance3D instance) const noexcept {
    return state->instance.holds(instance);
}

std::optional<RenderWorld3D::Hit> Text3D::raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    const Billboard3D& billboard = state->options.billboard;
    if (state->options.path) {
        return state->instance.raycast(world, billboard, state->mesher.getData(), ray, options);
    }

    return state->instance.raycast(world, billboard, state->block, ray, options);
}

std::optional<MeshInstance3D> Text3D::findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    const Billboard3D& billboard = state->options.billboard;
    if (state->options.path) {
        return state->instance.findInside(world, billboard, state->mesher.getData(), frustum, options);
    }

    return state->instance.findInside(world, billboard, state->block, frustum, options);
}

void Text3D::shiftOrigin(const math::DVec3& offset) {
    setTransform(offset.rebase(state->options.transform));
}

void Text3D::leave(RenderWorld3D& world) noexcept {
    state->instance.remove(world);
    state->moved = true;
}

} // namespace haylen::graphics3d
