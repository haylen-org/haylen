#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Effect.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichTextDocument.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/RichTextRegistry.hpp"

namespace haylen::text {

// Text written in BBCode markup, laid out with a font family and animated by effects and a typewriter reveal. Layouts are cached by width and scale, and each frame applies the effects and the reveal to a copy of the layout in storage that the next frame reuses, so a frame of effects allocates nothing once the text has drawn. Effects run while that copy is built, so a method that changes or lays out the text throws `std::logic_error` when an effect of the same text calls it.
class RichText final {
  public:
    RichText(std::string markup, RichTextOptions textOptions, std::shared_ptr<RichTextRegistry> textRegistry);

    // Reads markup into its paragraphs, runs and objects. Malformed markup throws `std::invalid_argument` naming the line and column of the problem.
    [[nodiscard]] static RichTextDocument parse(std::string_view markup);

    // Returns the markup that shows the text as it is, with its brackets, such as the message of another player.
    [[nodiscard]] static std::string escape(std::string_view text);

    // Replaces the markup, which starts the effects and the reveal again, while the markup that the text has already changes nothing. Effects must be registered by then.
    void setMarkup(std::string value);
    [[nodiscard]] const std::string& getMarkup() const noexcept {
        return source;
    }
    [[nodiscard]] const RichTextDocument& getDocument() const noexcept {
        return document;
    }

    // Lays the text out again with other options. The reveal keeps the count that shows, a text that shows whole stays whole, and a reveal whose speed becomes 0 shows the rest at once.
    void setOptions(RichTextOptions value);
    [[nodiscard]] const RichTextOptions& getOptions() const noexcept {
        return options;
    }
    void setMaxWidth(float value);

    // Draws the text in another color where its markup names none, without laying it out again, so a color that changes in every frame costs no layout.
    void setColor(math::Color value);
    void setScale(float value);

    // Moves the effects and the reveal forward.
    void update(float deltaSeconds);
    [[nodiscard]] double getTime() const noexcept {
        return time;
    }

    // Returns the layout at the current width, or at another width without changing it, which is how a container measures the text.
    [[nodiscard]] const Layout& getLayout();
    [[nodiscard]] const Layout& getLayout(float maxWidth);
    [[nodiscard]] math::Vec2 getSize();

    // Returns the layout of this moment, with the effects applied and the characters the reveal has not reached hidden.
    [[nodiscard]] const Layout& getFrame();

    // Grows with every layout that `getFrame` returns anew, so what keeps the shapes of a frame, such as a text of 3D, makes them again only then.
    [[nodiscard]] std::uint64_t getFrameRevision() const noexcept {
        return frameRevision;
    }

    // Return the payload of the link or the text of the hint under a point of the text block, once the reveal has reached its first character.
    [[nodiscard]] std::optional<std::string> getLinkAt(math::Vec2 point);
    [[nodiscard]] std::optional<std::string> getHintAt(math::Vec2 point);

    // Counts how many times the text was laid out, which grows only when its markup, its options besides the color, its width or its fonts change.
    [[nodiscard]] std::uint64_t getLayoutCount() const noexcept {
        return builds;
    }

    [[nodiscard]] std::size_t getCharacterCount();
    [[nodiscard]] std::size_t getVisibleCharacters();
    [[nodiscard]] float getVisibleRatio();

    // Shows the first characters, continuing the reveal from there when it runs, where a count beyond the text shows everything.
    void setVisibleCharacters(std::size_t value);
    void setVisibleRatio(float value);

    // Tells whether the reveal still has characters to show.
    [[nodiscard]] bool isRevealing();

    // Tells whether the text still moves by itself, through an effect or a reveal that runs.
    [[nodiscard]] bool isAnimating();

  private:
    // A layout with what it waited for when it was built: the revisions of the fonts of the system of its families and how many images of the markup were ready, and the revisions of the fonts of its families, which lay it out again once one of them changed.
    struct CachedLayout {
        float maxWidth = 0.0F;
        float scale = 1.0F;
        std::uint64_t generation = 0;
        Layout layout;
        std::uint64_t facesRevision = 0;
        std::uint64_t iconRevision = 0;
        std::uint64_t fontRevisions = 0;
        std::size_t readyImages = 0;
    };

    static constexpr std::size_t kCachedLayouts = 4;
    static debug::ObjectCounter& counter;

    static void validate(const RichTextOptions& value);
    static void validateWidth(float value);
    [[nodiscard]] static bool isPositive(float value) noexcept;
    static void applyReveal(Layout& revealed, std::size_t visible);

    void requireIdle() const;
    void readMarkup(std::string value);
    void resetReveal() noexcept;
    [[nodiscard]] CachedLayout& getCachedLayout(float maxWidth);

    // Returns whether a font or an image that a layout waited for arrived since it was built.
    [[nodiscard]] bool hasArrived(const CachedLayout& entry) const;
    [[nodiscard]] static std::uint64_t countFontRevisions(const Layout& laid) noexcept;
    [[nodiscard]] static std::uint64_t countFacesRevisions(const Layout& laid);
    [[nodiscard]] std::size_t countReadyImages() const;

    // The revision of the icons of the registry for a text that shows icons, or 0 for any other text, which an icon never lays out again.
    [[nodiscard]] std::uint64_t getIconRevision() const;
    [[nodiscard]] const std::vector<float>& getRevealTimes();

    // The moment the reveal reaches a count of characters and the share of the wait for the next one that lies past its last one.
    [[nodiscard]] float getRevealStart(std::size_t count) const noexcept;
    [[nodiscard]] float getRevealShare(std::size_t count) const noexcept;

    // Takes the effects that the names of the markup answer with now, and returns whether the effects of the registry changed since the last call.
    bool followEffects();
    void applyEffects(Layout& moved);
    void gatherRun(std::size_t effect);

    std::string source;
    RichTextDocument document;
    RichTextOptions options;
    std::shared_ptr<RichTextRegistry> registry;

    // The effect of each tag, which is empty while none answers its name.
    std::vector<Effect::Function> effects;
    std::uint64_t effectRevision = 0;
    std::vector<Effect::Parameters> parameters;
    std::list<CachedLayout> layouts;
    std::vector<float> revealTimes;

    // The first character inside the tag of each effect and the glyphs of the layout inside it, which stay as they are until the text lays out again.
    std::vector<std::size_t> effectStarts;
    std::vector<std::vector<std::size_t>> effectSlots;
    std::vector<Effect::Glyph> glyphStates;
    std::vector<Effect::Glyph> runGlyphs;
    Layout frame;
    std::optional<std::size_t> visibleCharacters;
    std::uint64_t builds = 0;
    std::uint64_t framedGeneration = 0;

    // The layout that `getFrame` returned last as it is, without a reveal or an effect, or 0 when it returned another frame since or the layout changed its colors.
    std::uint64_t wholeGeneration = 0;
    std::uint64_t frameRevision = 0;
    std::uint64_t timedGeneration = 0;
    float revealClock = 0.0F;
    double time = 0.0;
    bool frameDirty = true;
    bool applyingEffects = false;
    debug::TrackedObject tracked{counter};
};

} // namespace haylen::text
