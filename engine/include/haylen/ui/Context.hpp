#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/Video.hpp"
#include "haylen/input/PressTimes.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "haylen/ui/EventQueue.hpp"
#include "haylen/ui/GuiHandover.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/MessageStack.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/paint/PaintStats.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "haylen/ui/style/StyleKey.hpp"
#include "haylen/ui/style/StyleStats.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"

namespace haylen::audio {
class Waveform;
}

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics2d {
class DrawList2D;
} // namespace haylen::graphics2d

namespace haylen::input {
class Input;
class VirtualInput;
} // namespace haylen::input

namespace haylen::platform {
class EmbeddedRuntime;
}

namespace haylen::text {
class FontFamily;
class RichTextRegistry;
} // namespace haylen::text

namespace haylen::ui {

class Backend;
class Collection;
class CollectionCell;
class Component;
class ComponentRegistry;
class DisplayList;
class DragSession;
class FocusNavigator;
class LanguageProvider;
class NativeViewCompositor;
class NodeTable;

// Everything a component reads while it measures and draws, so no component reaches a global or another component.
class Context final {
  public:
    // How the transforms of the nodes being drawn move, scale and color a point, composed from the outermost node in, for draws that go around the vertices of a node.
    struct Reshape {
        math::Vec2 scale{1.0F, 1.0F};
        math::Vec2 offset{};
        math::Color color = math::Color::white();

        // Returns where a rectangle of the node lands on the screen.
        [[nodiscard]] math::Rect2D apply(const math::Rect2D& rect) const noexcept {
            const math::Vec2 first = rect.getMin() * scale + offset;
            const math::Vec2 second = rect.getMax() * scale + offset;
            return math::Rect2D::fromMinMax(math::Vec2::min(first, second), math::Vec2::max(first, second));
        }

        [[nodiscard]] math::Transform2D toTransform() const noexcept {
            return {.a = scale.x, .d = scale.y, .tx = offset.x, .ty = offset.y};
        }
    };

    // How the wheel or the trackpad moves an area along its axis in a frame: the distance in UI units toward its top or left end, how fast the fingers of a trackpad move it there in UI units per second, from the times that the system gave their samples, and how the area follows it. The steps of a wheel glide there, fingers on a trackpad that reports the phases of its gestures drag the content, stretching it past an end, and a precise device without phases moves the content within its range. Fingers that touch the trackpad over the area stop its motion, and fingers that leave it let the content go on by its own motion, which counts from `late` seconds before the frame as the fling of a finger does. The momentum that the system adds once they left arrives apart, for areas that have no motion of their own.
    struct WheelScroll {
        enum class Motion : std::uint8_t {
            None,
            Glide,
            Drag,
            Free,
        };

        float distance = 0.0F;
        float momentum = 0.0F;
        float velocity = 0.0F;
        Motion motion = Motion::None;
        bool touched = false;
        bool lifted = false;
        float late = 0.0F;
    };

    // Turns the events of the components of a collection cell into events of the collection while the cell draws. The events of the collection itself stay its own, or reach the collection whose cell it draws in.
    class EventRedirect final {
      public:
        EventRedirect(Context& drawing, Collection& drawnCollection, CollectionCell& drawnCell) noexcept;
        ~EventRedirect();

        EventRedirect(const EventRedirect&) = delete;
        EventRedirect& operator=(const EventRedirect&) = delete;

      private:
        friend class Context;

        Context& context;
        Collection& collection;
        CollectionCell& cell;
        const EventRedirect* previous;
    };

    // Sets the scale of the transforms that a node draws at while it records its paint, which the pictures it records rasterize for, and tells whether a picture read it, so the node records again only once that scale changes.
    class PaintScale final {
      public:
        PaintScale(Context& painting, math::Vec2 value) noexcept;
        ~PaintScale();

        PaintScale(const PaintScale&) = delete;
        PaintScale& operator=(const PaintScale&) = delete;

        [[nodiscard]] bool isRead() const noexcept {
            return read;
        }

      private:
        friend class Context;

        Context& context;
        PaintScale* previous;
        math::Vec2 scale;
        bool read = false;
    };

    // Lets a node that records its paint hear of every picture that it asks for while the scope lasts, or nobody for no node.
    class PictureListening final {
      public:
        PictureListening(Context& painting, Component* node) noexcept : context(painting) {
            context.pictureListener = node;
        }
        ~PictureListening() {
            context.pictureListener = nullptr;
        }

        PictureListening(const PictureListening&) = delete;
        PictureListening& operator=(const PictureListening&) = delete;

      private:
        Context& context;
    };

    // Returns the texture of a UI image path drawn at a scale, in pixels per unit of its natural size, which image files ignore and SVG documents rasterize for, or an empty texture while it is still loading.
    using ImageSource = std::function<graphics::Texture(std::string_view path, float scale)>;

    // Returns the natural size of a UI image path, the pixels of an image file or the size an SVG document gives itself, or zero while it is still loading.
    using ImageSizeSource = std::function<math::Vec2(std::string_view path)>;

    // Returns why a UI image path failed to load, or null for one that loads or arrived.
    using ImageFailureSource = std::function<const core::Failure*(std::string_view path)>;

    // Takes the straight color of a pixel of a picture, or nothing when the device could not read it back, and whether it came back from the GPU a frame or more after the read.
    using PixelRead = std::function<void(std::optional<math::Color> color, bool delayed)>;

    // Reads the color of a pixel of a UI image path, counted from 0 at the top left corner of the picture at its natural size, and hands it to the callback unless the owner ended first.
    using PixelSource = std::function<void(std::string_view path, int x, int y, PixelRead done, core::Lifetime owner)>;

    // Returns the family of a font name of the font library, which `text.addFontFamily` adds and themes name, or null for a name that no family answers.
    using FontSource = std::function<std::shared_ptr<text::FontFamily>(std::string_view name)>;

    // Returns the commands of a draw list that a plugin made through `haylen.graphics2d.DrawLists2D`.
    using DrawListSource = std::function<std::shared_ptr<const graphics2d::DrawList2D>(HaylenHandle list)>;

    // Returns the provider of the language services of a language that `LanguageProviders` holds, or null for a language that none answers.
    using LanguageSource = std::function<std::shared_ptr<LanguageProvider>(std::string_view language)>;

    // Returns a registered theme by name, or null for a name the UI does not know.
    using ThemeSource = std::function<const Theme*(std::string_view name)>;

    // Plays the sound of an interaction, and starts loading a sound file that a style names.
    using SoundPlayer = std::function<void(Theme::Sound role, const Theme::Cue& cue)>;
    using SoundLoader = std::function<void(std::string_view path)>;

    // A sound file of the package that a view plays: the sound once it loaded and its waveform once the task pool measured it, or the sentence of a load or a measure that failed.
    struct SoundFile {
        audio::Sound sound;
        std::shared_ptr<const audio::Waveform> waveform;
        std::string error;
    };

    // Returns the sound file of a path with its waveform, which start loading and measuring in the background the first time a view asks.
    using SoundFileSource = std::function<const SoundFile&(std::string_view path)>;

    // Plays a sound through the mixer for a node until the node stops the voice or the owner ends, which stops it.
    using VoiceSource = std::function<HaylenHandle(const audio::Sound& sound, const audio::MixerClient::PlayOptions& options, core::Lifetime owner)>;

    // Returns the mixer of the app, which the voices of the views play through.
    using MixerSource = std::function<audio::MixerClient()>;

    // Opens a video of the package for a node, which the video plugin keeps current until the node lets it go or ends.
    using VideoOpener = std::function<std::shared_ptr<graphics::Video>(std::string_view path, const graphics::Video::Options& options, core::Lifetime owner)>;

    // Lets go of a video that a node opened.
    using VideoCloser = std::function<void(const graphics::Video& video)>;

    // Returns the embedded app of a number that `platform::EmbeddedRuntime::getId` gives, or null for a number that names none.
    using RuntimeSource = std::function<std::shared_ptr<platform::EmbeddedRuntime>(std::uint64_t id)>;

    // The sources a context reads images, fonts, the providers of languages, themes and the textures of styles from, the draw lists of plugins, the player of the sounds of the UI, the sound files, the voices and the videos of the views that play them, the embedded apps that views show, and the formatter that writes the dates and the names of the calendar of pickers.
    struct Sources {
        ImageSource images;
        ImageSizeSource imageSizes;
        ImageFailureSource imageFailures;
        FontSource fonts;
        DrawListSource drawLists;
        LanguageSource languages;
        ThemeSource themes;
        Theme::TextureLoader textures;
        SoundPlayer sounds;
        SoundLoader soundFiles;
        PixelSource pixels;
        SoundFileSource soundViews;
        VoiceSource voices;
        MixerSource mixer;
        VideoOpener videos;
        VideoCloser closedVideos;
        RuntimeSource runtimes;
        localization::FormatterClient formatter;
    };

    Context(Backend& uiBackend, FocusNavigator& focusNavigator, DragSession& dragSession, ItemStack& itemStack, GuiInspector& guiInspector, localization::CatalogsClient textCatalogs, const input::Input& devices, core::JobSystem& jobSystem, Sources sources, std::shared_ptr<text::RichTextRegistry> registry);

    // The active theme, which every node reads from unless a node around it gives a theme or a style of its own.
    void setTheme(const Theme& value) noexcept {
        if (layers.front().theme != &value) {
            changeLayoutEnvironment();
        }

        layers.front().theme = &value;
    }

    // Takes what changed in the theme that the active theme or a registered theme became: only the kinds that read a changed token, or whose component style changed, resolve their styles and record their paint again, the nodes that name a class do so when a class changed, and layout runs again when a changed token or a value of a changed style takes room. A new filter of pictures records every paint again.
    void changeTheme(const Theme::Changes& changes, ComponentRegistry& components);

    // While a node is measured, arranged or drawn, every token it reads from the theme joins the tokens its kind reads, which a change of the theme compares with what it changes.
    class ReadingScope final {
      public:
        ReadingScope(Context& context, Theme::Tokens& reads) noexcept : owner(context), previous(std::exchange(context.reading, &reads)) {}
        ~ReadingScope() {
            owner.reading = previous;
        }

        ReadingScope(const ReadingScope&) = delete;
        ReadingScope& operator=(const ReadingScope&) = delete;

      private:
        Context& owner;
        Theme::Tokens* previous;
    };

    // The revision of the classes of the themes, which grows when a class changes, so a node that names classes resolves its style again.
    [[nodiscard]] std::uint64_t getClassRevision() const noexcept {
        return classRevision;
    }

    // A node with a theme, named as registered, or a style pushes it around its measuring and drawing, so it and every node inside it read its values. A node that draws also loads the sounds of its style.
    void pushStyle(std::string_view themeName, const Style* style, bool drawing);
    void popStyle();

    [[nodiscard]] math::Color getColor(Theme::Color role) const noexcept;
    // The value of a metric for the node being measured or drawn. The heights of the controls, the rows and the bars that hold a line of text grow with the text scale by as much as that line, so the text keeps its room inside them, and the icons beside text grow with it.
    [[nodiscard]] float getMetric(Theme::Metric role) const noexcept;

    // Returns the value of a metric as it grows with the text scale, for a value that comes from elsewhere, such as the theme itself.
    [[nodiscard]] float growWithText(Theme::Metric role, float value) const noexcept;

    // How much taller the text scale makes a line of a font role, which a row that holds that line under another one grows by too.
    [[nodiscard]] float getLineGrowth(Theme::Font role) const noexcept;

    // How many times larger the text scale makes the body text, at least 1, which the widths that hold text in units grow by, such as those of the columns of a grid.
    [[nodiscard]] float getWidthGrowth() const noexcept;

    // The tokens of the theme around the node: a length such as `space.medium`, a color of the palette by its name without the prefix, which throws for a name the palette does not hold, a level of elevation, which takes a level between two levels from the line between them, and a step of the type scale.
    [[nodiscard]] float getLength(Theme::Length token) const noexcept;
    [[nodiscard]] math::Color getPaletteColor(std::string_view name) const;
    [[nodiscard]] Theme::Elevation getElevation(float level) const noexcept;
    [[nodiscard]] const Theme::TypeStyle& getType(Theme::TypeRole role) const noexcept;

    // The theme of the node being measured or drawn: the innermost theme that a node around it names, or the active theme.
    [[nodiscard]] const Theme& getTheme() const noexcept;

    // The conditions of the system that styles tell apart, such as `dark`, `reducedMotion`, `coarsePointer` and the platform, which the UI sets every frame.
    void setSystemConditions(StyleKey value) noexcept {
        systemConditions = value;
    }

    // The width class and the orientation of the area of the GUI being drawn, which the GUI sets around its drawing and gives back afterwards.
    [[nodiscard]] StyleKey getAreaConditions() const noexcept {
        return areaConditions;
    }
    void setAreaConditions(StyleKey value) noexcept {
        areaConditions = value;
    }

    // Every condition that holds for the node being measured or drawn, `rtl` among them while it reads right to left.
    [[nodiscard]] StyleKey getConditions() const noexcept {
        const StyleKey direction = isRightToLeft() ? StyleKey::of(StyleKey::Condition::Rtl) : StyleKey();
        return systemConditions | areaConditions | direction;
    }

    // Returns the physics that a gesture of a finger, or of a wheel or a trackpad, moves an area with: the physics that the area names, or that of the theme, with `Platform` resolved for the platform the app runs on.
    [[nodiscard]] ScrollPhysics getScrollPhysics(std::optional<ScrollPhysics> value, bool finger) const noexcept;

    // Returns how far the wheels and the trackpads scroll in this frame in UI units: `scrollLine` for each step of a wheel and the points a trackpad moved, with positive values for scrolling up and to the left.
    [[nodiscard]] math::Vec2 getWheelDistance() const noexcept;

    // Returns the wheel of the frame for an area that scrolls along one axis, and nothing while the gesture belongs to another area. A gesture keeps the axis it starts along and goes to the innermost area under the pointer that can move along it the way it scrolls, then stays with that area until it pauses. The `position` is how far the area shows from its top or left end, out of `maximum`, and `hovered` says whether the pointer is over the area and nothing covers it.
    [[nodiscard]] WheelScroll takeWheel(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, double position, double maximum, bool hovered);

    // Returns whether the finger that drags belongs to an area that it pressed and that can scroll along `horizontal`. The finger goes to the innermost such area once it travels past the slop along that axis more than across it, or at once to an area whose gliding content it caught, and stays with it until it lifts. Such an area follows the finger alone, outside the chains of nested areas that the areas of the engine form.
    [[nodiscard]] bool takeDrag(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal);

    // Returns how far an area scrolls in this frame, toward its bottom or right end when positive, while the player drags an item near one of its ends: within a quarter of its length or the theme metric `listRowHeight`, whichever is shorter, in the innermost area that can move that way, faster the closer the item gets to the edge. The `position` is how far the area shows from its top or left end, out of `maximum`.
    [[nodiscard]] float takeEdgeScroll(ItemStack::Id area, const math::Rect2D& bounds, bool horizontal, double position, double maximum);

    // A scroll that brings a node into view hands the arguments of its `scrollTo` to the scrolls that draw in this frame and the next one, since a command may come between two frames, so every scroll that holds the node brings it into view too, from the innermost one out to the scrolls around it.
    void revealNode(const core::Json& arguments);
    [[nodiscard]] const core::Json* getRevealedNode() const noexcept {
        return revealedNode && frame <= revealFrame + 1 ? &*revealedNode : nullptr;
    }

    // Holds an item that the pointer drags outside drag and drop, such as the lifted item of a collection, for the next frame, so it scrolls the areas it nears.
    void carryItem() noexcept;

    [[nodiscard]] const Theme::Image* getSurface(Theme::Surface role) const;

    // Plays the sound that the styles and the theme around the node being drawn give an interaction, if any.
    void playSound(Theme::Sound role) const;

    [[nodiscard]] const std::string& getFontName(Theme::Font role) const noexcept;

    // The size of the em square of a font role in UI units, which the text scale grows by the curve of the family of the role, and the size the theme and the styles give it before the text scale.
    [[nodiscard]] float getFontSize(Theme::Font role) const noexcept;
    [[nodiscard]] float getBaseFontSize(Theme::Font role) const noexcept;

    // Returns the size in UI units that text of a size in UI units takes in a family: the text scale grows its size in points of the screen by its curve, and the largest text scale that the nodes around it allow bounds it.
    [[nodiscard]] float scaleText(float size, platform::TextCurve::Family family) const noexcept;

    // How long a press rests before it is a long press, in seconds: the `longPressDuration` that the theme names, or the time of the system for a theme that names none.
    [[nodiscard]] float getLongPressDuration() const noexcept;
    void setLongPressDuration(float system) noexcept {
        longPressDuration = system;
    }

    // The least side of what a finger presses, in UI units: the `touchTarget` that the theme names, or that of the system for a theme that names none.
    [[nodiscard]] float getTouchTarget() const noexcept;
    void setTouchTarget(float points) noexcept {
        touchTarget = points;
    }

    // How much larger the text of the UI draws than the sizes of the theme and the styles, a curve for each family of text, such as the text size the user set in the system.
    void setTextScale(const platform::TextCurve& value) noexcept {
        if (textCurve != value) {
            changeLayoutEnvironment();
        }

        textCurve = value;
    }
    [[nodiscard]] const platform::TextCurve& getTextCurve() const noexcept {
        return textCurve;
    }

    // How much larger body text draws, the one number that sums the curve up.
    [[nodiscard]] float getTextScale() const noexcept {
        return textCurve.getFactor();
    }

    // The largest share that the text scale may grow the text of the node being measured or drawn by, which a node that sets `maxTextScale` lowers for itself and the nodes inside it.
    [[nodiscard]] float getMaxTextScale() const noexcept {
        return maxTextScale;
    }

    // Bounds the text scale of a node and the nodes inside it while it is measured, arranged or drawn, when the node sets `maxTextScale`.
    class TextScaleScope final {
      public:
        TextScaleScope(Context& context, std::optional<float> bound) noexcept : owner(context), previous(context.maxTextScale) {
            if (bound) {
                context.maxTextScale = std::min(previous, *bound);
            }
        }
        ~TextScaleScope() {
            owner.maxTextScale = previous;
        }

        TextScaleScope(const TextScaleScope&) = delete;
        TextScaleScope& operator=(const TextScaleScope&) = delete;

      private:
        Context& owner;
        float previous;
    };
    [[nodiscard]] bool isFontBold(Theme::Font role) const noexcept;
    [[nodiscard]] bool isFontItalic(Theme::Font role) const noexcept;
    [[nodiscard]] bool hasLigatures(Theme::Font role) const noexcept;

    // Returns the text a value shows: its literal, or its key translated into the current language, which the context keeps until the next frame begins.
    [[nodiscard]] std::string_view getText(const TextValue& value);

    // Returns a text of the UI itself in the current language, or in English while the catalog lacks its key, which the context keeps until the next frame begins.
    [[nodiscard]] std::string_view getText(EngineTexts::Id id) {
        return getText(engineTexts[static_cast<std::size_t>(id)]);
    }

    // Returns the text that the catalog holds for a key, or nothing for a key that it lacks.
    [[nodiscard]] std::optional<std::string> findTranslation(std::string_view key) const;

    // Returns a number that changes whenever a translated text may read another way, such as with the language or with texts that a source delivers, which code that keeps a translation compares.
    [[nodiscard]] std::uint64_t getTextRevision() const noexcept {
        return catalogs.isPresent() ? catalogs.getRevision() : 1U;
    }

    // Returns empty storage for a text that stays valid until the next frame begins, such as a translation, the bullets of a password or a shortened line, from slots that frames reuse.
    [[nodiscard]] std::string& getFrameText();

    // Returns the code points of a text, valid until the next frame begins, from slots that frames reuse.
    [[nodiscard]] std::u32string_view getFrameCodePoints(std::string_view text);

    // Returns storage for the boxes of a selection that a component draws, which frames reuse.
    [[nodiscard]] std::vector<math::Rect2D>& getSelectionBoxes() noexcept {
        return selectionBoxes;
    }

    // Returns the texture that draws a picture over `size` UI units at the density of the screen and the scale of the transforms around it, or an empty texture while it loads and for an empty path, which names no picture.
    [[nodiscard]] graphics::Texture getImage(std::string_view path, math::Vec2 size) const;

    // Returns the texture of a picture at a scale in pixels per unit of its natural size, for draws that size it themselves, such as rich text.
    [[nodiscard]] graphics::Texture getImageAtScale(std::string_view path, float scale) const;

    // The natural size of a picture in UI units, zero while it loads and for an empty path.
    [[nodiscard]] math::Vec2 getImageSize(std::string_view path) const;

    // The natural size of a picture of the theme, which no node that listens to its pictures tells as its own.
    [[nodiscard]] math::Vec2 getThemeImageSize(std::string_view path) const;

    // Reads the color of a pixel of a picture, from the pixels on the CPU at once while the app keeps the picture loaded as an `image` asset, and otherwise from the GPU as the UI draws its next frame, which hands the color over a frame or more later as delayed. A pixel outside the picture, or of a picture that still loads, has no color.
    void readPixel(std::string_view path, int x, int y, PixelRead done, core::Lifetime owner) const;

    // The sound file of a path of the package `content/` folder with its waveform, which start loading and measuring in the background the first time a view asks, so the sound and the waveform stay empty until they arrive.
    [[nodiscard]] const SoundFile& getSoundFile(std::string_view path) const;

    // Plays a sound for a node through the mixer, whose voice stops once the owner ends, so a view that goes never leaves its sound playing.
    HaylenHandle playVoice(const audio::Sound& sound, const audio::MixerClient::PlayOptions& options, core::Lifetime owner) const;
    [[nodiscard]] audio::MixerClient getMixer() const;

    // Opens a video of a path of the package `content/` folder for a node, which loads in the background and plays until the node closes it or ends, so a view that goes never leaves its video playing.
    [[nodiscard]] std::shared_ptr<graphics::Video> openVideo(std::string_view path, const graphics::Video::Options& options, core::Lifetime owner) const;
    void closeVideo(const graphics::Video& video) const;

    // Returns the embedded app that a view shows by its number, or null for a number that names none.
    [[nodiscard]] std::shared_ptr<platform::EmbeddedRuntime> findRuntime(std::uint64_t id) const;

    // Returns the family of a theme font role, or of a UI font name, which throws for a name the UI does not know.
    [[nodiscard]] std::shared_ptr<text::FontFamily> getFontFamily(Theme::Font role) const;
    [[nodiscard]] std::shared_ptr<text::FontFamily> getFontFamily(std::string_view name) const;

    // Returns the commands of a draw list of a plugin, which `Painter::drawList` places in the paint of a node. Throws `core::ContractError` for a list that was released, that left a clip, a fade or a filter open or in an app without the 2D graphics of the engine.
    [[nodiscard]] std::shared_ptr<const graphics2d::DrawList2D> getDrawList(HaylenHandle list) const;
    [[nodiscard]] std::shared_ptr<LanguageProvider> findLanguageProvider(std::string_view language) const {
        return sources.languages(language);
    }

    // An id that no other request to the providers of languages took, so a provider that answers several editors tells their requests apart.
    [[nodiscard]] std::uint64_t makeRequestId() noexcept {
        return ++requestIds;
    }
    [[nodiscard]] const std::shared_ptr<text::RichTextRegistry>& getTextRegistry() const noexcept {
        return textRegistry;
    }

    [[nodiscard]] Backend& getBackend() const noexcept {
        return backend;
    }

    // The elements that screen readers read, which the components add as they draw while the tree is enabled.
    [[nodiscard]] AccessibilityTree& getAccessibility() noexcept {
        return accessibility;
    }

    [[nodiscard]] FocusNavigator& getFocus() const noexcept {
        return focus;
    }

    // The drag and drop that every GUI shares.
    [[nodiscard]] DragSession& getDrag() const noexcept {
        return drag;
    }

    // The scopes of the ids of the items being drawn, and the disabled scopes around them, whose items take no input and draw at the disabled opacity of the theme.
    [[nodiscard]] ItemStack& getItems() const noexcept {
        return items;
    }
    template <typename Name> void pushId(const Name& name) {
        items.pushId(name);
    }
    void popId() {
        items.popId();
    }
    template <typename Name> [[nodiscard]] ItemStack::Id getId(const Name& name) const noexcept {
        return items.getId(name);
    }
    void beginDisabled(bool disabled) {
        items.beginDisabled(disabled, getMetric(Theme::Metric::DisabledOpacity));
    }
    void endDisabled() {
        items.endDisabled();
    }
    [[nodiscard]] bool isDisabled() const noexcept {
        return items.isDisabled();
    }
    [[nodiscard]] const input::Input& getInput() const noexcept {
        return input;
    }

    // The job system of the engine, whose task pool runs the work of a component that would hold a frame up, such as a search of a long document.
    [[nodiscard]] core::JobSystem& getJobs() const noexcept {
        return jobs;
    }

    // On-screen controls report every frame the virtual buttons they hold and the stick values they set. Applying them sets what the frame reported and releases what stops being reported, and the names stay while they are reported, so a steady frame allocates nothing.
    void holdButton(std::string_view name);

    // Holds a button that was let go and pressed again since the last frame.
    void pressButtonAgain(std::string_view name);
    void setStick(std::string_view name, math::Vec2 value);
    void applyControls(input::VirtualInput& controls);
    void releaseControls(input::VirtualInput& controls);

    // The stacks the messages of the navigation share, so messages shown together never cover each other.
    [[nodiscard]] MessageStack& getMessages() noexcept {
        return messages;
    }

    // Converts between design coordinates, such as those of a touch, and UI coordinates.
    [[nodiscard]] math::Vec2 toUi(math::Vec2 designPoint) const noexcept;
    [[nodiscard]] math::Vec2 toDesign(math::Vec2 uiPoint) const noexcept;
    [[nodiscard]] math::Rect2D toDesign(const math::Rect2D& uiRect) const noexcept;

    void beginFrame(double now, float delta) noexcept;
    [[nodiscard]] std::uint64_t getFrame() const noexcept {
        return frame;
    }
    [[nodiscard]] double getTime() const noexcept {
        return time;
    }
    [[nodiscard]] float getDeltaSeconds() const noexcept {
        return deltaSeconds;
    }

    // Asks for the next frame, for a part of the UI that still moves, such as a list that glides, a message that comes in or a spinner, so an app that redraws on change draws until the UI rests. Every frame starts without the request.
    void requestFrame() noexcept {
        frameRequested = true;
    }
    [[nodiscard]] bool isFrameRequested() const noexcept {
        return frameRequested;
    }

    // Asks for the frame that comes once the seconds of the time of the UI passed, for a part of the UI that changes at a known moment and rests until then, such as a caret that blinks, a message that leaves after its time or a carousel that turns by itself, so an app that redraws on change draws nothing in the frames between. The earliest moment that the frame asks for wins, and every frame starts without one.
    void requestFrameAfter(double seconds) noexcept;
    [[nodiscard]] std::optional<double> getFrameWake() const noexcept {
        return frameWake;
    }

    // Events go to the queue of the GUI being drawn, or nowhere between the drawings of GUIs.
    [[nodiscard]] EventQueue* getEventQueue() const noexcept {
        return events;
    }
    void setEventQueue(EventQueue* value) noexcept {
        events = value;
    }

    // The node being drawn, which the parts that it draws tell what the person does to them.
    [[nodiscard]] Component* getDrawingNode() const noexcept {
        return drawingNode;
    }
    void setDrawingNode(Component* value) noexcept {
        drawingNode = value;
    }

    // Whether the GUI being drawn moves with a change of screens, so its nodes lie away from the place that their layout gives them at rest.
    [[nodiscard]] bool isPosed() const noexcept {
        return posed;
    }
    void setPosed(bool value) noexcept {
        posed = value;
    }

    // Names the entry that an area of the node being drawn shows, such as a row of a list, which the presses and the long presses of the node over the area name as their item. The name lasts until the node drew, and a node that listens to neither keeps none.
    void nameItem(std::string_view item, const math::Rect2D& area);

    // The entry of the node under a point, the one named last where several lie there, or an empty name, and the end of the names of the node.
    [[nodiscard]] std::string_view findItem(const Component& node, math::Vec2 point) const noexcept;
    void dropItems(const Component& node) noexcept;

    // Reports an event of the node, such as `Button::Clicked`, which reaches the collection whose cell the node draws in as an event of the collection with the cell it came from.
    template <typename T> void emit(const Component& component, const T& event) {
        EventQueue& queue = requireEventQueue();
        const EventRedirect* into = findRedirect(component);
        if (into == nullptr) {
            component.writeBound();
            queue.push(component.getId(), event);
        } else {
            // The focus and a cancel change nothing of the item that the cell shows, so they reach the collection without writing the node back into it.
            constexpr bool notice = T::kName == "focus" || T::kName == "blur" || T::kName == "cancel";
            const NodeEvent::Cell& cell = describeCell(*into, component, notice);
            queue.push(getRedirectId(*into), event, &cell);
        }

        if (inspector.isInspecting()) {
            inspector.logEvent(component.getKind(), queue[queue.size() - 1]);
        }
    }

    // The node being drawn takes the pointer over an area of the window being built, such as the frame of its popup or the box of a touch control while it shows, which keeps the pointer from the app and from what lies under it, unless the node draws inside a node that lets the pointer through.
    void blockPointer(const math::Rect2D& area);

    // A node whose `pointer` is `none` draws itself and the nodes inside it between these calls, so the areas they block or take keep no pointer.
    void beginIgnoringPointer() noexcept {
        ++ignoringPointer;
    }
    void endIgnoringPointer() noexcept {
        --ignoringPointer;
    }

    // The display list of the GUI being drawn, which the nodes enter as they draw, or null outside the drawing of a GUI.
    void setDisplayList(DisplayList* value) noexcept {
        displayList = value;
    }
    [[nodiscard]] DisplayList* getDisplayList() const noexcept {
        return displayList;
    }

    // The node table of the GUI being drawn, which gives a handle to a node that its GUI never built, such as a node of a collection cell, or null outside the drawing of a GUI.
    void setNodeTable(NodeTable* value) noexcept {
        nodeTable = value;
    }
    [[nodiscard]] NodeTable* getNodeTable() const noexcept {
        return nodeTable;
    }

    // The compositor that places the native views of the GUIs on the window, null where the UI shows none.
    void setNativeViews(NativeViewCompositor* value) noexcept {
        nativeViews = value;
    }
    [[nodiscard]] NativeViewCompositor* getNativeViews() const noexcept {
        return nativeViews;
    }

    // The pane that what draws now shows in, the pane of a GUI or a pane of a node of its own, such as a popup, which the display list keeps with each node, so a press hits what the person saw on top.
    [[nodiscard]] std::optional<Panes::Id> getPointerPane() const noexcept;

    // Adds a part of the node being drawn that a press presses on its own, such as the arrow of a stepper or a row of a list, to the display list of its GUI, inside the node, with the id that names it in the pointer state of the node and whether a press on it claims the pointer at once, such as the knob of a slider that follows the pointer wherever it moves.
    void addPointerPart(const math::Rect2D& area, std::uint32_t part, bool claims = false);

    // Gives the focus to the item that a press of its node pressed as the press goes down. A finger inside an area that scrolls, which may still take it, and one that the UI holds since a field edits give it once they tap, or once the finger rested on the item for the time of a long press, so a finger that scrolls leaves the focus where it was. An item that cannot take the focus leaves it there too.
    void focusPress(const PointerState::Press& press, ItemStack::Id item, const math::Rect2D& bounds);

    // The layout of the GUIs depends on what every node reads from around it, the theme, the fonts, the text scale, the direction of the UI and the images, so a change of any of them changes the revision, and every measure that the GUIs kept from an earlier revision is measured again.
    void changeLayoutEnvironment() noexcept {
        ++layoutRevision;
        ++paintRevision;
    }
    [[nodiscard]] std::uint64_t getLayoutRevision() const noexcept {
        return layoutRevision;
    }

    // The pixels and the points of the screen in each unit decide measures too, such as the gap of a scroll bar and the pixel grid the edges round to, so a change of either changes the revision.
    void noticeScreen(math::Vec2 density, float pointsPerUnit) noexcept;

    // What the nodes paint depends on what their layout depends on and on the density of the screen, which rasterizes their pictures, so a change of either changes the revision and every node records its paint again.
    [[nodiscard]] std::uint64_t getPaintRevision() const noexcept {
        return paintRevision;
    }

    // Replays the part of the draw list of the node being drawn at this point of the window being built, with the transforms of the nodes around it and moved by the offset from the coordinates of its layout to those of its draw, such as the scrolls around it. The frame keeps the owner of the lists alive until it renders.
    void playNode(std::shared_ptr<const void> owner, const DrawList& list, std::span<const DrawList> nodeLayers, DrawListPlayer::Part part, math::Vec2 offset);

    // Returns an empty draw list that stays valid until the next frame begins, from lists that frames reuse, for paint that a component records again every frame it draws, such as the chrome of a popup or a tooltip.
    [[nodiscard]] DrawList& getFrameDrawList();

    // Replays a draw list at this point of the window being built, in the coordinates of the bounds the node being drawn draws in, with the transforms of the nodes around it. The list stays valid until the frame renders.
    void play(const DrawList& list);

    // The counters of the layout of this frame, which the GUIs add to as they lay out, and those of the frame before, which the statistics show.
    [[nodiscard]] LayoutStats& getLayoutStats() noexcept {
        return layoutStats;
    }
    [[nodiscard]] const LayoutStats& getLastLayoutStats() const noexcept {
        return lastLayoutStats;
    }

    // The counters of the styles and of the paint of this frame, which the nodes add to as they draw, and those of the frame before.
    [[nodiscard]] StyleStats& getStyleStats() noexcept {
        return styleStats;
    }
    [[nodiscard]] const StyleStats& getLastStyleStats() const noexcept {
        return lastStyleStats;
    }
    [[nodiscard]] PaintStats& getPaintStats() noexcept {
        return paintStats;
    }
    [[nodiscard]] const PaintStats& getLastPaintStats() const noexcept {
        return lastPaintStats;
    }

    // While it lives, the work of the GUIs that draw stays out of the counters, as that of the windows of the debug tools does, so the counters tell the work of the GUIs of the app alone.
    class UncountedScope final {
      public:
        explicit UncountedScope(Context& context) noexcept : owner(context), layout(context.layoutStats), style(context.styleStats), paint(context.paintStats) {}
        ~UncountedScope() {
            owner.layoutStats = layout;
            owner.styleStats = style;
            owner.paintStats = paint;
        }

        UncountedScope(const UncountedScope&) = delete;
        UncountedScope& operator=(const UncountedScope&) = delete;

      private:
        Context& owner;
        LayoutStats layout;
        StyleStats style;
        PaintStats paint;
    };

    // The inspector of the GUIs, which the screen and every surface share and the development tools read.
    [[nodiscard]] GuiInspector& getInspector() noexcept {
        return inspector;
    }
    [[nodiscard]] const GuiInspector& getInspector() const noexcept {
        return inspector;
    }

    // The handover of the GUIs that a hot reload builds again, which forgets the GUIs it kept as the next frame begins.
    [[nodiscard]] GuiHandover& getHandover() noexcept {
        return handover;
    }

    // Moves what the nodes draw next from where the layout placed them, such as the content of a scroll by its offset or the children of a node by its transform, until `popTranslation`, where a translation adds to those around it. The translation of a node holds the keyboard lift too, and the unlifted translation leaves it out.
    void pushTranslation(math::Vec2 offset);
    void popTranslation();
    [[nodiscard]] math::Vec2 getTranslation() const noexcept {
        return translations.back() - math::Vec2{0.0F, keyboardLift};
    }
    [[nodiscard]] math::Vec2 getUnliftedTranslation() const noexcept {
        return translations.back();
    }

    // Moves every node that the GUI being drawn draws up by `value`, so its text field being edited shows above the on-screen keyboard, while its layout keeps every node where it placed it.
    void setKeyboardLift(float value) noexcept {
        keyboardLift = value;
    }
    [[nodiscard]] float getKeyboardLift() const noexcept {
        return keyboardLift;
    }

    // A touch control marks its area every frame it draws, so a finger that lands on it belongs to the touch controls until it lifts, as `Backend` describes.
    void addTouchControl(const math::Rect2D& area);

    // A rounded surface pushes its area and corner radius around the drawing of the nodes inside it, so their highlights round concentric with its corners. Popups, dialogs and the other windows of their own never take the corners of a surface around them.
    void pushEnclosure(const math::Rect2D& bounds, float radius);
    void popEnclosure();

    // Returns the radii of the top-left, top-right, bottom-right and bottom-left corners of a highlight, such as a selected row: concentric with a corner of the innermost enclosure that the highlight comes within its radius of, and `radius` elsewhere.
    [[nodiscard]] std::array<float, 4> getInnerRadii(const math::Rect2D& bounds, float radius) const;

    // Nodes whose transform scales, fades or tints them push it around their drawing, with the shift that moves only how they look, such as a node that slides to its new place.
    void pushReshape(const Transform& shape, math::Vec2 center, math::Vec2 shift = {});
    void popReshape();

    // Draws what follows until `endPane` in a pane of its own, such as a popup, a tooltip, a message or a window, which keeps its look whatever the transforms of the nodes around it. The items keep their ids.
    void beginPane(const Panes::Options& options);
    void endPane();

    // Draws what follows until `endFlight` in the flight pane of the pane being drawn, above the panes of every GUI, cut to the area and without the transforms of the nodes around it, as a shared element that flies between two screens. The pane takes no input.
    void beginFlight(const math::Rect2D& area);
    void endFlight();

    // Draws what follows until `endDragLayer` in the drag layer, a pane above the panes of every GUI that takes no input, without the transforms of the nodes around it, such as what the pointer drags.
    void beginDragLayer();
    void endDragLayer();
    [[nodiscard]] Reshape getReshape() const noexcept;

    // Returns the transforms of the nodes that began drawing in the current pane. The clip rectangles of the pane lie where they apply, since the nodes around the pane move its whole paint onto the screen once they drew it, while the vertices of the node itself move only with the node.
    [[nodiscard]] Reshape getPaneReshape() const;

    // Returns the clip of the current pane in the units of the nodes being drawn, which is the part of the screen where they show, or nothing while the transforms drawn in the pane scale them to nothing.
    [[nodiscard]] std::optional<math::Rect2D> getClip() const;

    // Clips what the node draws next to a rectangle in its units until `popClip`, which the display list of the GUI being drawn records too, for the pane it draws in.
    void pushClip(const math::Rect2D& bounds);
    void popClip() const;

    // The direction and language of the whole UI, which nodes change for themselves and their children by pushing their own around their measuring and drawing. The direction is left to right or right to left, and the language is a BCP 47 tag or empty.
    void setBaseWriting(text::Direction direction, std::string language);
    void pushWriting(std::optional<text::Direction> direction, std::optional<std::string> language);
    void popWriting();
    [[nodiscard]] text::Direction getDirection() const noexcept;
    [[nodiscard]] bool isRightToLeft() const noexcept {
        return getDirection() == text::Direction::RightToLeft;
    }
    [[nodiscard]] const std::string& getLanguage() const noexcept;

    // The formatter of the engine, whose client answers `unsupported` where no plugin provides one.
    [[nodiscard]] const localization::FormatterClient& getFormatter() const noexcept {
        return sources.formatter;
    }

    // Returns where a rectangle laid out inside an area from the left goes in the direction of the UI, which is its mirror image across the area when the UI reads right to left.
    [[nodiscard]] math::Rect2D mirror(const math::Rect2D& rect, const math::Rect2D& area) const noexcept;

    // Returns where an extent starts along the width of an area, where start and end follow the direction of the UI.
    [[nodiscard]] float alignHorizontally(Alignment alignment, float start, float available, float size) const noexcept;

  private:
    // The height of a line of most fonts, as a share of the size of its em square.
    static constexpr float kLineShare = 1.25F;

    // Fills the translation of a value with a key from the catalog.
    void translate(const TextValue& value) const;

    [[nodiscard]] EventQueue& requireEventQueue() const;
    [[nodiscard]] const EventRedirect* findRedirect(const Component& component) const noexcept;
    [[nodiscard]] static const std::string& getRedirectId(const EventRedirect& into);
    [[nodiscard]] static const NodeEvent::Cell& describeCell(const EventRedirect& into, const Component& component, bool notice);

    // A theme or a style that a node pushed, of which the values of the style come first.
    // An entry of a node being drawn and the area that shows it.
    struct NamedItem {
        const Component* node = nullptr;
        std::string_view item;
        math::Rect2D area;
    };

    struct Layer {
        const Theme* theme = nullptr;
        const Style* style = nullptr;
    };

    [[nodiscard]] const Theme::Cue* findSound(Theme::Sound role) const noexcept;

    // Returns the color of a role that the layers below the end give, from the node being drawn out to the active theme.
    [[nodiscard]] math::Color findColor(Theme::Color role, std::size_t end) const noexcept;

    // Marks a token that the node being measured or drawn reads.
    template <typename Token> void noteRead(Token token) const noexcept {
        if (reading != nullptr) {
            reading->add(token);
        }
    }

    // Returns the first value the layers give, from the node being drawn out to the active theme.
    template <typename Value, typename FromStyle, typename FromTheme> [[nodiscard]] Value resolve(const FromStyle& fromStyle, const FromTheme& fromTheme) const;

    struct Writing {
        text::Direction direction = text::Direction::LeftToRight;
        std::string language;
    };

    // The transforms of the nodes being drawn, and of those among them that began drawing in the pane that is current where the level starts.
    struct ReshapeLevel {
        Reshape whole{};
        Reshape inPane{};
        Reshape aroundPane{};
        std::optional<Panes::Id> pane;
    };

    // Starts a pane of its own, which keeps its look whatever the transforms of the nodes around it, until `popReshape`.
    void pushPlainReshape();

    // Returns the transforms of the nodes around the current pane, which move the clips of its paint onto the screen.
    [[nodiscard]] Reshape getClipReshape() const noexcept;
    [[nodiscard]] DrawListPlayer::Segment makeSegment(const DrawList& list, math::Vec2 offset) const;

    [[nodiscard]] static Reshape compose(const Reshape& outer, const Transform& shape, math::Vec2 center, math::Vec2 shift) noexcept;

    struct Enclosure {
        math::Rect2D bounds;
        float radius = 0.0F;
        std::optional<Panes::Id> pane;
    };

    Backend& backend;
    FocusNavigator& focus;
    DragSession& drag;
    ItemStack& items;
    GuiInspector& inspector;
    localization::CatalogsClient catalogs;
    std::array<TextValue, EngineTexts::kCount> engineTexts = EngineTexts::toValues();
    const input::Input& input;
    core::JobSystem& jobs;
    Sources sources;
    std::shared_ptr<text::RichTextRegistry> textRegistry;
    std::uint64_t requestIds = 0;

    // The active theme at the bottom and the themes and styles the nodes being drawn push above it.
    std::vector<Layer> layers{Layer{}};
    StyleKey systemConditions;
    StyleKey areaConditions;
    EventQueue* events = nullptr;
    DisplayList* displayList = nullptr;
    NodeTable* nodeTable = nullptr;
    NativeViewCompositor* nativeViews = nullptr;
    int ignoringPointer = 0;
    bool posed = false;
    Component* pictureListener = nullptr;
    Component* drawingNode = nullptr;
    std::vector<NamedItem> namedItems;
    const EventRedirect* redirect = nullptr;
    // How a frame holds a virtual button of the on-screen controls.
    enum class ButtonHold : std::uint8_t {
        None,
        Held,
        Again,
    };

    ButtonHold& findButton(std::string_view name);

    // The virtual buttons and sticks of on-screen controls, with how the frame held each button and the value it gave each stick.
    std::map<std::string, ButtonHold, std::less<>> heldButtons;
    std::map<std::string, std::optional<math::Vec2>, std::less<>> sticks;
    std::vector<ReshapeLevel> reshapes;
    std::vector<Enclosure> enclosures;
    MessageStack messages;

    // The texts the frame keeps, in slots that frames reuse and that never move while the frame draws.
    std::deque<std::string> frameTexts;
    std::size_t frameTextCount = 0;
    std::deque<std::u32string> frameCodePoints;
    std::size_t frameCodePointCount = 0;
    std::deque<DrawList> frameDrawLists;
    std::size_t frameDrawListCount = 0;
    std::vector<math::Rect2D> selectionBoxes;

    // The direction and language in effect, from the whole UI at the bottom to the node being drawn at the top.
    std::vector<Writing> writings{Writing{}};
    std::vector<math::Vec2> translations{math::Vec2{}};
    float keyboardLift = 0.0F;
    LayoutStats layoutStats;
    LayoutStats lastLayoutStats;
    StyleStats styleStats;
    StyleStats lastStyleStats;
    PaintStats paintStats;
    PaintStats lastPaintStats;
    GuiHandover handover;
    std::uint64_t layoutRevision = 1;
    math::Vec2 screenDensity;
    float screenPointsPerUnit = 0.0F;
    std::uint64_t paintRevision = 1;
    math::Vec2 paintDensity{};
    PaintScale* paintScale = nullptr;
    std::uint64_t frame = 0;
    double time = 0.0;
    float deltaSeconds = 0.0F;
    float longPressDuration = input::PressTimes::kLongPress;

    // The points of the smallest control for a finger that the system asks for.
    float touchTarget = 0.0F;
    platform::TextCurve textCurve;
    float maxTextScale = std::numeric_limits<float>::infinity();
    Theme::Tokens* reading = nullptr;
    std::uint64_t classRevision = 0;
    bool frameRequested = false;
    std::optional<double> frameWake;
    std::optional<core::Json> revealedNode;
    std::uint64_t revealFrame = 0;
    AccessibilityTree accessibility;
};

} // namespace haylen::ui
