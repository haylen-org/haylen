#include "debug/TexturesWindow.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "debug/ByteText.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/components/choices/Combo.hpp"
#include "ui/components/choices/SegmentedControl.hpp"
#include "ui/components/inputs/NumberField.hpp"
#include "ui/components/media/ImageView.hpp"

namespace haylen::debug {

bool TexturesWindow::isShown() const {
    return debug.isTexturesVisible();
}

void TexturesWindow::close() {
    debug.setTexturesVisible(false);
}

// A body that shows again lists the textures at once and keeps the texture chosen before.
core::Json TexturesWindow::buildBody() {
    listed.clear();
    info.clear();
    elapsed = kRefreshSeconds;
    controlsChanged = true;
    pictureShown = false;

    // The range takes any number that a texture of floats holds.
    const core::Json range{{"kind", "haylen.numberField"}, {"decimals", 4}, {"step", 0.05}, {"min", std::numeric_limits<float>::lowest()}, {"max", std::numeric_limits<float>::max()}};
    const core::Json whole{{"kind", "haylen.numberField"}, {"min", 0}, {"max", 0}};

    // clang-format off
    return core::Json::array({
        {{"kind", "haylen.combo"}, {"id", "texture"}, {"placeholder", "No texture"}, {"items", core::Json::array()}},
        {{"kind", "haylen.label"}, {"id", "info"}, {"text", kHint}, {"color", "textMuted"}},
        {{"kind", "haylen.imageView"}, {"id", "view"}, {"height", kViewHeight}, {"visible", false}},
        {{"kind", "haylen.label"}, {"id", "pixel"}, {"text", ""}, {"color", "textMuted"}, {"visible", false}},
        makeField("mipLevel", "Mip level", whole),
        makeField("layer", "Layer", whole),
        makeFaces(),
        makeChannels(),
        makeField("low", "Black at", range),
        makeField("high", "White at", range),
    });
    // clang-format on
}

core::Json TexturesWindow::makeField(std::string_view id, std::string_view text, core::Json field) {
    field["id"] = id;
    field["grow"] = 1;
    field["minWidth"] = 0;
    const core::Json label{{"kind", "haylen.label"}, {"text", text}, {"width", 140}};
    return {{"kind", "haylen.row"}, {"id", std::format("{}Row", id)}, {"align", "center"}, {"visible", false}, {"children", core::Json::array({label, std::move(field)})}};
}

// The channels show by their letters, `RGBA`, `RGB`, `R`, `G`, `B` and `A`.
core::Json TexturesWindow::makeChannels() {
    core::Json items = core::Json::array({{{"id", kAutomatic}, {"text", "Auto"}}});
    for (const auto& [name, channels] : core::EnumNames<graphics::TextureDisplay::Channels>::kNames) {
        const bool colors = channels == graphics::TextureDisplay::Channels::Rgba || channels == graphics::TextureDisplay::Channels::Rgb;
        std::string text(name.substr(0, colors ? name.size() : 1));
        for (char& letter : text) {
            letter = static_cast<char>(letter - 'a' + 'A');
        }
        items.push_back({{"id", name}, {"text", std::move(text)}});
    }

    return {{"kind", "haylen.segmentedControl"}, {"id", "channels"}, {"selected", kAutomatic}, {"items", std::move(items)}, {"visible", false}};
}

// The faces of a cube come in the order of its layers.
core::Json TexturesWindow::makeFaces() {
    core::Json items = core::Json::array();
    for (const std::string_view face : {"+X", "-X", "+Y", "-Y", "+Z", "-Z"}) {
        items.push_back({{"id", std::to_string(items.size())}, {"text", face}});
    }

    return {{"kind", "haylen.segmentedControl"}, {"id", "face"}, {"selected", "0"}, {"items", std::move(items)}, {"visible", false}};
}

void TexturesWindow::choose(const graphics::Texture& texture, const graphics::TextureDisplay& value) {
    graphics::Device::validateDisplay(texture, value);
    if (texture.isView()) {
        throw std::invalid_argument("The texture window shows whole textures, and this one is a view of another texture. Show the texture that it views.");
    }

    chosen = texture.getResource();
    display = value;
    controlsChanged = true;
}

void TexturesWindow::readTextures(std::vector<graphics::Texture>& textures) const {
    engine.getGraphics().readTextures(textures);
    std::erase_if(textures, [this](const graphics::Texture& texture) { return texture.isView() || texture.getResource()->isFrame() || (picture.isValid() && texture == picture.getTexture()); });
}

void TexturesWindow::release() {
    if (!picture.isValid()) {
        return;
    }

    pictureName.disconnect();
    picture = {};
    pictureShown = false;
}

void TexturesWindow::update(ui::Gui& gui, double seconds) {
    elapsed += seconds;
    if (elapsed >= kRefreshSeconds) {
        elapsed = 0.0;
        listTextures(gui);
    }

    const graphics::Texture texture(chosen.lock());
    if (!texture.isValid()) {
        showNothing(gui);
        return;
    }

    // A streamed texture lets go of its larger levels while nothing draws them.
    display.place.mipLevel = std::clamp(display.place.mipLevel, texture.getLoadedLevel(), texture.getMipLevels() - 1);
    display.place.layer = std::clamp(display.place.layer, 0, texture.getLevelLayers(display.place.mipLevel) - 1);
    showControls(gui, texture);
    draw(gui, texture);
}

// The textures with a name come first in the order of their names, and the others follow in the order they were made. The list lets go of the textures at once, so it keeps none alive.
void TexturesWindow::listTextures(ui::Gui& gui) {
    readTextures(living);
    // clang-format off
    std::ranges::stable_sort(living, [](const graphics::Texture& first, const graphics::Texture& second) {
        if (first.getLabel().empty() != second.getLabel().empty()) {
            return second.getLabel().empty();
        }

        return first.getLabel() < second.getLabel();
    });
    // clang-format on

    listing.clear();
    for (const graphics::Texture& texture : living) {
        listing.push_back({.id = texture.getId(), .text = getName(texture)});
    }
    living.clear();

    if (listing == listed) {
        return;
    }

    std::swap(listing, listed);
    core::Json items = core::Json::array();
    for (const Entry& entry : listed) {
        items.push_back({{"id", std::to_string(entry.id)}, {"text", entry.text}});
    }

    gui.set("texture", {{"items", std::move(items)}});
}

std::string TexturesWindow::getName(const graphics::Texture& texture) {
    if (!texture.getLabel().empty()) {
        return std::string(texture.getLabel());
    }

    return std::format("{} {}, {} x {}", texture.getResource()->isTarget() ? "Render target" : "Texture", texture.getId(), texture.getWidth(), texture.getHeight());
}

std::string TexturesWindow::describe(const graphics::Texture& texture) {
    std::string text = std::format("{} x {}", texture.getWidth(), texture.getHeight());
    if (texture.getDepth() > 1) {
        std::format_to(std::back_inserter(text), " x {}", texture.getDepth());
    }

    std::format_to(std::back_inserter(text), ", \"{}\", \"{}\"", graphics::Texture::typeName(texture.getType()), core::EnumNames<gpu::Device::PixelFormat>::name(texture.getFormat()));
    if (texture.getMipLevels() > 1) {
        std::format_to(std::back_inserter(text), ", {} mip levels", texture.getMipLevels());
    }

    if (texture.getLoadedLevel() > 0) {
        std::format_to(std::back_inserter(text), " of which the first {} are not loaded", texture.getLoadedLevel());
    }

    if (texture.getLayers() > 1) {
        std::format_to(std::back_inserter(text), ", {} layers", texture.getLayers());
    }

    text += ", ";
    ByteText::append(text, static_cast<std::int64_t>(texture.getResource()->getBytes()));
    return text;
}

bool TexturesWindow::hasFaces(const graphics::Texture& texture) noexcept {
    return texture.getType() == gpu::Device::TextureType::Cube || texture.getType() == gpu::Device::TextureType::CubeArray;
}

float TexturesWindow::getRangeGap(float bound) noexcept {
    return std::max(kLeastRange, std::abs(bound) * kRangeShare);
}

math::Vec2 TexturesWindow::getLevelSize(const graphics::Texture& texture) const noexcept {
    return {static_cast<float>(std::max(1, texture.getWidth() >> display.place.mipLevel)), static_cast<float>(std::max(1, texture.getHeight() >> display.place.mipLevel))};
}

// The controls follow the display when it changes, and the texture when its size, its levels or its memory do. Each bound of the range keeps the other field on its side.
void TexturesWindow::showControls(ui::Gui& gui, const graphics::Texture& texture) {
    std::string described = describe(texture);
    if (!controlsChanged && described == info) {
        return;
    }

    controlsChanged = false;
    info = std::move(described);
    gui.set("texture", {{"selected", std::to_string(texture.getId())}});
    gui.set("info", {{"text", info}});

    const bool faces = hasFaces(texture);
    const int layers = texture.getLevelLayers(display.place.mipLevel) / (faces ? kFaces : 1);
    const int layer = faces ? display.place.layer / kFaces : display.place.layer;
    gui.set("mipLevelRow", {{"visible", texture.getMipLevels() > 1}});
    gui.set("mipLevel", {{"min", texture.getLoadedLevel()}, {"max", texture.getMipLevels() - 1}, {"value", display.place.mipLevel}});
    gui.set("layerRow", {{"visible", layers > 1}});
    gui.set("layer", {{"max", layers - 1}, {"value", layer}});
    gui.set("face", {{"visible", faces}, {"selected", std::to_string(display.place.layer % kFaces)}});
    gui.set("channels", {{"visible", true}, {"selected", display.channels ? core::EnumNames<graphics::TextureDisplay::Channels>::name(*display.channels) : kAutomatic}});
    gui.set("lowRow", {{"visible", true}});
    gui.set("low", {{"max", display.high - getRangeGap(display.high)}, {"value", display.low}});
    gui.set("highRow", {{"visible", true}});
    gui.set("high", {{"min", display.low + getRangeGap(display.low)}, {"value", display.high}});
    gui.set("pixel", {{"visible", true}, {"text", "Point at the picture to read a pixel."}});
}

void TexturesWindow::showNothing(ui::Gui& gui) {
    if (!pictureShown && info.empty()) {
        return;
    }

    info.clear();
    controlsChanged = true;
    gui.set("texture", {{"selected", ""}});
    gui.set("info", {{"text", kHint}});
    for (const std::string_view id : {"view", "pixel", "mipLevelRow", "layerRow", "face", "channels", "lowRow", "highRow"}) {
        gui.set(id, {{"visible", false}});
    }
    release();
}

// The picture has a pixel for every pixel of the level, so the view reads the pixels of the texture, unless the level is larger than the picture may be.
void TexturesWindow::draw(ui::Gui& gui, const graphics::Texture& texture) {
    const math::Vec2 size = getLevelSize(texture);
    const float scale = std::min(1.0F, static_cast<float>(kPictureSide) / std::max(size.x, size.y));
    const int width = std::max(1, static_cast<int>(size.x * scale));
    const int height = std::max(1, static_cast<int>(size.y * scale));
    if (!picture.isValid() || picture.getWidth() != width || picture.getHeight() != height) {
        picture = engine.getGraphics().createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
        pictureName = engine.getService<ui::Ui>().getImages().addTexture(kPicture, picture.getTexture());
    }

    if (!pictureShown) {
        gui.set("view", {{"image", kPicture}, {"visible", true}});
        pictureShown = true;
    }

    engine.getGraphics().displayTexture(engine.getFrameComposer(), texture, display, picture);
}

void TexturesWindow::hear(ui::Gui& gui, const ui::NodeEvent& event) {
    const std::string& id = event.getId();
    if (const auto* picked = event.as<ui::Combo::Changed>(); picked != nullptr && id == "texture") {
        pick(picked->selected);
        return;
    }

    if (const auto* segment = event.as<ui::SegmentedControl::Changed>(); segment != nullptr) {
        if (id == "channels") {
            display.channels = core::EnumNames<graphics::TextureDisplay::Channels>::fromName(segment->selected);
        } else if (id == "face") {
            const int cube = display.place.layer / kFaces;
            display.place.layer = cube * kFaces + (segment->selected.front() - '0');
        }

        controlsChanged = true;
        return;
    }

    if (const auto* changed = event.as<ui::NumberField::Changed>(); changed != nullptr) {
        setNumber(id, changed->value);
        return;
    }

    const auto* pointed = event.as<ui::ImageView::Pointed>();
    const graphics::Texture texture(chosen.lock());
    if (pointed == nullptr || !texture.isValid() || !picture.isValid()) {
        return;
    }

    const math::Vec2 size = getLevelSize(texture);
    const int x = static_cast<int>((static_cast<float>(pointed->x) + 0.5F) * size.x / static_cast<float>(picture.getWidth()));
    const int y = static_cast<int>((static_cast<float>(pointed->y) + 0.5F) * size.y / static_cast<float>(picture.getHeight()));
    gui.set("pixel", {{"text", pointed->color.empty() ? std::format("Pixel {}, {}", x, y) : std::format("Pixel {}, {} shows {}", x, y, pointed->color)}});
}

// Another texture shows from its first level, whole and with the channels of its kind.
void TexturesWindow::pick(std::string_view id) {
    std::uint32_t wanted = 0;
    const std::from_chars_result read = std::from_chars(id.data(), id.data() + id.size(), wanted);
    if (read.ec != std::errc{}) {
        return;
    }

    readTextures(living);
    const auto found = std::ranges::find(living, wanted, &graphics::Texture::getId);
    if (found != living.end()) {
        chosen = found->getResource();
        display = {};
        controlsChanged = true;
    }
    living.clear();
}

void TexturesWindow::setNumber(std::string_view id, double value) {
    if (id == "mipLevel") {
        display.place.mipLevel = static_cast<int>(value);
    } else if (id == "layer") {
        const graphics::Texture texture(chosen.lock());
        const int whole = static_cast<int>(value);
        display.place.layer = texture.isValid() && hasFaces(texture) ? whole * kFaces + display.place.layer % kFaces : whole;
    } else if (id == "low") {
        display.low = std::min(static_cast<float>(value), display.high - getRangeGap(display.high));
    } else if (id == "high") {
        display.high = std::max(static_cast<float>(value), display.low + getRangeGap(display.low));
    }

    controlsChanged = true;
}

} // namespace haylen::debug
