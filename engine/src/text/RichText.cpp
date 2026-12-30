#include "haylen/text/RichText.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/text/FontFamily.hpp"
#include "haylen/text/SystemFonts.hpp"
#include "haylen/text/Typesetter.hpp"
#include "math/ColorCheck.hpp"
#include "text/LayoutBuilder.hpp"
#include "text/MarkupParser.hpp"

namespace haylen::text {

debug::ObjectCounter& RichText::counter = *new debug::ObjectCounter("RichText", debug::ObjectCounter::Kind::Native);

RichText::RichText(std::string markup, RichTextOptions textOptions, std::shared_ptr<RichTextRegistry> textRegistry) : options(std::move(textOptions)), registry(std::move(textRegistry)) {
    if (!registry) {
        throw std::invalid_argument("Rich text needs the registry of text effects and icons.");
    }

    validate(options);
    readMarkup(std::move(markup));
}

RichTextDocument RichText::parse(std::string_view markup) {
    return MarkupParser(markup).parse();
}

std::string RichText::escape(std::string_view text) {
    std::string markup;
    markup.reserve(text.size());
    for (const char letter : text) {
        if (letter == '[') {
            markup += "[lb]";
        } else if (letter == ']') {
            markup += "[rb]";
        } else {
            markup += letter;
        }
    }

    return markup;
}

void RichText::validate(const RichTextOptions& value) {
    if (!value.family) {
        throw std::invalid_argument("Rich text needs a font family.");
    }

    if (!isPositive(value.size) || !isPositive(value.scale) || !isPositive(value.lineSpacing)) {
        throw std::invalid_argument("Rich text needs a positive size, scale and line spacing.");
    }

    validateWidth(value.maxWidth);
    math::ColorCheck::check(value.color, "color", "rich text");

    if (!(value.revealSpeed >= 0.0F)) {
        throw std::invalid_argument("Rich text cannot reveal at a negative speed.");
    }
}

void RichText::validateWidth(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("Rich text needs a finite maximum width.");
    }
}

bool RichText::isPositive(float value) noexcept {
    return std::isfinite(value) && value > 0.0F;
}

// A text effect runs while the frame is built, so it can neither change the text it runs on nor lay it out.
void RichText::requireIdle() const {
    if (applyingEffects) {
        throw std::logic_error("A text effect cannot change or lay out the rich text it runs on.");
    }
}

void RichText::setMarkup(std::string value) {
    requireIdle();
    if (value != source) {
        readMarkup(std::move(value));
    }
}

// Unknown tags name effects, which must be registered, so a typo in a tag reads as a missing effect at the place it was written.
void RichText::readMarkup(std::string value) {
    RichTextDocument parsed = parse(value);
    std::vector<Effect::Function> functions;
    std::vector<Effect::Parameters> attributes;
    const std::uint64_t revision = registry->getEffectRevision();
    for (const RichTextDocument::Effect& effect : parsed.effects) {
        const Effect::Function* found = registry->findEffect(effect.name);
        if (found == nullptr) {
            throw std::invalid_argument("Rich text markup at line " + std::to_string(effect.line) + ", column " + std::to_string(effect.column) + ": The markup \"[" + effect.name + "]\" is neither a tag nor a registered text effect.");
        }

        functions.push_back(*found);
        attributes.emplace_back(effect.name, effect.parameters);
    }

    source = std::move(value);
    document = std::move(parsed);
    effects = std::move(functions);
    effectRevision = revision;
    parameters = std::move(attributes);
    layouts.clear();
    time = 0.0;
    resetReveal();
}

void RichText::setOptions(RichTextOptions value) {
    requireIdle();
    validate(value);
    const bool endsReveal = options.revealSpeed > 0.0F && value.revealSpeed == 0.0F;
    options = std::move(value);
    layouts.clear();
    frameDirty = true;
    if (endsReveal) {
        visibleCharacters.reset();
    }
}

void RichText::setMaxWidth(float value) {
    requireIdle();
    validateWidth(value);
    options.maxWidth = value;
    frameDirty = true;
}

// Every layout keeps its places and takes the color, so the reveal and the effects go on over the same characters.
void RichText::setColor(math::Color value) {
    requireIdle();
    math::ColorCheck::check(value, "color", "rich text");
    if (value == options.color) {
        return;
    }

    options.color = value;
    for (CachedLayout& entry : layouts) {
        LayoutBuilder::recolor(document, value, entry.layout);
    }

    wholeGeneration = 0;
    frameDirty = true;
}

void RichText::setScale(float value) {
    requireIdle();

    if (!isPositive(value)) {
        throw std::invalid_argument("Rich text needs a positive scale.");
    }

    options.scale = value;
    frameDirty = true;
}

void RichText::resetReveal() noexcept {
    revealClock = 0.0F;
    visibleCharacters = options.revealSpeed > 0.0F ? std::optional<std::size_t>(0) : std::nullopt;
    frameDirty = true;
}

void RichText::update(float deltaSeconds) {
    requireIdle();

    if (!(deltaSeconds >= 0.0F && std::isfinite(deltaSeconds))) {
        throw std::invalid_argument("Rich text moves forward by a number of seconds that is finite and not negative.");
    }

    time += deltaSeconds;

    // A layout that waited for an image or a font of the system is built again at its next use once one of them arrived.
    std::erase_if(layouts, [this](const CachedLayout& entry) { return hasArrived(entry); });

    if (options.revealSpeed > 0.0F && visibleCharacters) {
        // The times come first, since those of a new layout move the clock.
        const std::vector<float>& times = getRevealTimes();
        revealClock += deltaSeconds;
        const auto next = std::ranges::upper_bound(times, revealClock);
        visibleCharacters = next == times.end() ? std::nullopt : std::optional(static_cast<std::size_t>(next - times.begin()));
    }

    frameDirty = true;
}

// Layouts stay cached for the last few widths, so a container that measures at one width and draws at another lays out once for each.
RichText::CachedLayout& RichText::getCachedLayout(float maxWidth) {
    requireIdle();

    // A font of a family that changed, such as one that hot reload read again, and an icon that came or left lay every layout of the text out again.
    const std::uint64_t iconRevision = getIconRevision();
    std::erase_if(layouts, [iconRevision](const CachedLayout& entry) { return entry.iconRevision != iconRevision || countFacesRevisions(entry.layout) != entry.facesRevision; });

    for (auto entry = layouts.begin(); entry != layouts.end(); ++entry) {
        if (entry->maxWidth == maxWidth && entry->scale == options.scale) {
            layouts.splice(layouts.begin(), layouts, entry);
            return layouts.front();
        }
    }

    RichTextOptions at = options;
    at.maxWidth = maxWidth;
    LayoutBuilder::Workspace workspace(Typesetter::shareSegmenters(options.family->getFaces().regular->getTypesetter()));
    Layout built;
    LayoutBuilder(document, at, *registry, workspace, built).build();
    const std::uint64_t fontRevisions = built.waitingForFonts ? countFontRevisions(built) : 0;
    const std::size_t readyImages = built.waitingForImages ? countReadyImages() : 0;
    const std::uint64_t facesRevision = countFacesRevisions(built);
    layouts.push_front({.maxWidth = maxWidth, .scale = options.scale, .generation = ++builds, .layout = std::move(built), .facesRevision = facesRevision, .iconRevision = iconRevision, .fontRevisions = fontRevisions, .readyImages = readyImages});

    if (layouts.size() > kCachedLayouts) {
        layouts.pop_back();
    }

    return layouts.front();
}

bool RichText::hasArrived(const CachedLayout& entry) const {
    if (entry.layout.waitingForFonts && countFontRevisions(entry.layout) != entry.fontRevisions) {
        return true;
    }

    return entry.layout.waitingForImages && countReadyImages() != entry.readyImages;
}

// The revisions only grow, so their sum changes once any font of the system of the families arrives.
std::uint64_t RichText::countFontRevisions(const Layout& laid) noexcept {
    std::uint64_t sum = 0;
    for (const std::shared_ptr<FontFamily>& family : laid.families) {
        const std::shared_ptr<SystemFonts>& system = family->getFaces().systemFonts;
        sum += system ? system->getRevision() : 0;
    }

    return sum;
}

std::uint64_t RichText::countFacesRevisions(const Layout& laid) {
    std::uint64_t sum = 0;
    for (const std::shared_ptr<FontFamily>& family : laid.families) {
        sum += family->getRevision();
    }

    return sum;
}

std::size_t RichText::countReadyImages() const {
    return static_cast<std::size_t>(std::ranges::count_if(document.images, [this](const RichTextDocument::Image& image) { return options.images(image.path).isValid(); }));
}

std::uint64_t RichText::getIconRevision() const {
    return document.icons.empty() ? 0 : registry->getIconRevision();
}

const Layout& RichText::getLayout() {
    return getCachedLayout(options.maxWidth).layout;
}

const Layout& RichText::getLayout(float maxWidth) {
    validateWidth(maxWidth);
    return getCachedLayout(maxWidth).layout;
}

math::Vec2 RichText::getSize() {
    return getLayout().size;
}

// The times belong to one layout, since a font or a shaper that comes or leaves may join the letters of the text into other characters. The clock moves to the same place of the new times, so a layout that changes in every frame, such as one whose speed a tween animates, holds no reveal up.
const std::vector<float>& RichText::getRevealTimes() {
    const CachedLayout& current = getCachedLayout(options.maxWidth);
    if (timedGeneration == current.generation) {
        return revealTimes;
    }

    const std::size_t shown = visibleCharacters.value_or(0);
    const float share = getRevealShare(shown);
    revealTimes.clear();
    float clock = 0.0F;
    for (const Layout::Character& character : current.layout.characters) {
        clock += character.pause + (options.revealSpeed > 0.0F ? 1.0F / (options.revealSpeed * character.speed) : 0.0F);
        revealTimes.push_back(clock);
    }

    timedGeneration = current.generation;
    revealClock = getRevealStart(shown);
    revealClock += share * (getRevealStart(shown + 1) - revealClock);
    return revealTimes;
}

float RichText::getRevealStart(std::size_t count) const noexcept {
    const std::size_t reached = std::min(count, revealTimes.size());
    return reached == 0 ? 0.0F : revealTimes[reached - 1];
}

float RichText::getRevealShare(std::size_t count) const noexcept {
    const float start = getRevealStart(count);
    const float wait = getRevealStart(count + 1) - start;
    return wait > 0.0F ? std::clamp((revealClock - start) / wait, 0.0F, 1.0F) : 0.0F;
}

std::size_t RichText::getCharacterCount() {
    return getLayout().characters.size();
}

std::size_t RichText::getVisibleCharacters() {
    const std::size_t count = getCharacterCount();
    return std::min(visibleCharacters.value_or(count), count);
}

float RichText::getVisibleRatio() {
    const std::size_t count = getCharacterCount();
    return count == 0 ? 1.0F : static_cast<float>(getVisibleCharacters()) / static_cast<float>(count);
}

// A text that shows whole has no count, so it stays whole when a later layout has more characters.
void RichText::setVisibleCharacters(std::size_t value) {
    const std::vector<float>& times = getRevealTimes();
    frameDirty = true;
    if (value >= times.size()) {
        visibleCharacters.reset();
        return;
    }

    visibleCharacters = value;
    revealClock = value == 0 ? 0.0F : times[value - 1];
}

void RichText::setVisibleRatio(float value) {
    if (std::isnan(value)) {
        throw std::invalid_argument("The visible ratio of rich text must be a number.");
    }

    setVisibleCharacters(static_cast<std::size_t>(std::lround(std::clamp(value, 0.0F, 1.0F) * static_cast<float>(getCharacterCount()))));
}

bool RichText::isRevealing() {
    return getVisibleCharacters() < getCharacterCount();
}

bool RichText::isAnimating() {
    return !effects.empty() || (options.revealSpeed > 0.0F && isRevealing());
}

std::optional<std::string> RichText::getLinkAt(math::Vec2 point) {
    const std::size_t visible = getVisibleCharacters();
    for (const Layout::Area& area : getLayout().links) {
        if (area.firstCharacter < visible && area.rect.contains(point)) {
            return document.links[area.index];
        }
    }

    return std::nullopt;
}

std::optional<std::string> RichText::getHintAt(math::Vec2 point) {
    const std::size_t visible = getVisibleCharacters();
    for (const Layout::Area& area : getLayout().hints) {
        if (area.firstCharacter < visible && area.rect.contains(point)) {
            return document.hints[area.index];
        }
    }

    return std::nullopt;
}

bool RichText::followEffects() {
    const std::uint64_t revision = document.effects.empty() ? effectRevision : registry->getEffectRevision();
    if (revision == effectRevision) {
        return false;
    }

    effectRevision = revision;
    for (std::size_t index = 0; index < effects.size(); ++index) {
        const Effect::Function* found = registry->findEffect(document.effects[index].name);
        effects[index] = found != nullptr ? *found : Effect::Function();
    }

    return true;
}

// Effects see every glyph of their tag, counted from the first character inside the tag, even one that draws nothing, such as a space or an image. Each effect runs once over the glyphs of its tag, from the outermost tag in, so an inner effect sees what the outer one changed.
void RichText::applyEffects(Layout& moved) {
    if (effectStarts.size() != effects.size()) {
        effectStarts.assign(effects.size(), 0);
        effectSlots.resize(effects.size());
        for (std::vector<std::size_t>& slots : effectSlots) {
            slots.clear();
        }

        for (std::size_t slot = 0; slot < moved.glyphs.size(); ++slot) {
            for (const std::size_t effect : document.styles[moved.glyphs[slot].style].effects) {
                effectSlots[effect].push_back(slot);
            }
        }

        std::vector<bool> seen(effects.size(), false);
        for (std::size_t character = 0; character < moved.characters.size(); ++character) {
            for (const std::size_t effect : document.styles[moved.characters[character].style].effects) {
                if (!seen[effect]) {
                    seen[effect] = true;
                    effectStarts[effect] = character;
                }
            }
        }
    }

    glyphStates.resize(moved.glyphs.size());
    for (std::size_t slot = 0; slot < moved.glyphs.size(); ++slot) {
        const Layout::Glyph& glyph = moved.glyphs[slot];
        glyphStates[slot] = {.character = glyph.character, .codePoint = glyph.codePoint, .position = {glyph.position.x, glyph.baseline}, .color = glyph.color};
    }

    for (std::size_t effect = 0; effect < effects.size(); ++effect) {
        gatherRun(effect);
        if (runGlyphs.empty()) {
            continue;
        }

        if (!effects[effect]) {
            continue;
        }

        effects[effect]({.glyphs = runGlyphs, .time = time}, parameters[effect]);
        const std::vector<std::size_t>& slots = effectSlots[effect];
        for (std::size_t member = 0; member < slots.size(); ++member) {
            glyphStates[slots[member]] = runGlyphs[member];
        }
    }

    for (std::size_t slot = 0; slot < moved.glyphs.size(); ++slot) {
        Layout::Glyph& glyph = moved.glyphs[slot];
        if (document.styles[glyph.style].effects.empty()) {
            continue;
        }

        const Effect::Glyph& state = glyphStates[slot];
        glyph.position += state.offset;
        glyph.baseline += state.offset.y;
        glyph.color = state.color;
        glyph.visible = state.visible;
    }
}

// Collects the glyphs inside the tag of the effect, with their index counted from the start of the tag, into the storage that every frame reuses.
void RichText::gatherRun(std::size_t effect) {
    runGlyphs.clear();
    for (const std::size_t slot : effectSlots[effect]) {
        Effect::Glyph& state = glyphStates[slot];
        state.index = state.character - std::min(effectStarts[effect], state.character);
        runGlyphs.push_back(state);
    }
}

// Characters the reveal has not reached hide, and the backgrounds and lines of partly revealed text end at the last revealed character, which is at their left when their text reads right to left.
void RichText::applyReveal(Layout& revealed, std::size_t visible) {
    for (Layout::Glyph& glyph : revealed.glyphs) {
        glyph.visible = glyph.visible && glyph.character < visible;
    }

    for (Layout::Image& image : revealed.images) {
        image.visible = image.character < visible;
    }

    for (Layout::Area& link : revealed.links) {
        link.visible = link.firstCharacter < visible;
    }

    for (Layout::Area& hint : revealed.hints) {
        hint.visible = hint.firstCharacter < visible;
    }

    for (Layout::Box& box : revealed.boxes) {
        box.visible = box.firstCharacter < visible;
        const bool followsText = box.kind == Layout::Box::Kind::Background || box.kind == Layout::Box::Kind::Underline || box.kind == Layout::Box::Kind::Strike;
        if (!box.visible || !followsText || box.lastCharacter < visible) {
            continue;
        }

        const math::Rect2D& last = revealed.characters[visible - 1].box;
        if (box.rightToLeft) {
            const float right = box.rect.getRight();
            box.rect.x = std::min(last.x, right);
            box.rect.width = right - box.rect.x;
        } else {
            box.rect.width = std::max(0.0F, last.getRight() - box.rect.x);
        }
    }
}

const Layout& RichText::getFrame() {
    const std::size_t visible = getVisibleCharacters();
    const CachedLayout& current = getCachedLayout(options.maxWidth);
    const bool revealing = visible < current.layout.characters.size();
    if (effects.empty() && !revealing) {
        if (wholeGeneration != current.generation) {
            wholeGeneration = current.generation;
            ++frameRevision;
        }

        return current.layout;
    }

    if (followEffects()) {
        frameDirty = true;
    }

    if (!frameDirty && framedGeneration == current.generation) {
        return frame;
    }

    if (framedGeneration != current.generation) {
        effectStarts.clear();
    }

    frame = current.layout;
    applyingEffects = true;
    try {
        applyEffects(frame);
    } catch (...) {
        applyingEffects = false;
        throw;
    }

    applyingEffects = false;

    if (revealing) {
        applyReveal(frame, visible);
    }

    framedGeneration = current.generation;
    wholeGeneration = 0;
    ++frameRevision;
    frameDirty = false;
    return frame;
}

} // namespace haylen::text
