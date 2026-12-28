#pragma once

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/NineSlice2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/ui/Invalidation.hpp"
#include "haylen/ui/ScrollPhysics.hpp"

namespace haylen::ui {

class ComponentStyle;

// Every semantic color, metric, font, surface and sound a component may ask for, so no component reads a literal, with the tokens that styles name: the raw colors of its palette, the steps of its spacing and corner radii, its elevation, its motion, its type scale and its density.
class Theme final {
  public:
    // Colors come in families: surfaces, states, borders, text, the accent and four tones. A tone has its fill, the ink written on that fill, a subtle background and a text color readable on the window.
    enum class Color : std::uint8_t {
        Background,
        Window,
        Panel,
        Raised,
        Tooltip,
        Overlay,
        Shadow,
        Hover,
        Pressed,
        Selection,
        Focus,
        Caret,
        Border,
        BorderStrong,
        Scrollbar,
        ScrollbarHover,
        ScrollbarTrack,
        Track,
        Knob,
        Text,
        TextMuted,
        TextDisabled,
        OnTooltip,
        Accent,
        AccentHover,
        AccentStrong,
        OnAccent,
        AccentBackground,
        AccentText,
        Success,
        OnSuccess,
        SuccessBackground,
        SuccessText,
        Warning,
        OnWarning,
        WarningBackground,
        WarningText,
        Danger,
        DangerHover,
        DangerStrong,
        OnDanger,
        DangerBackground,
        DangerText,
        Information,
        OnInformation,
        InformationBackground,
        InformationText,
        Glass,
        SurfaceTint,
        CodeKeyword,
        CodeType,
        CodeFunction,
        CodeConstant,
        CodeNumber,
        CodeString,
        CodeEscape,
        CodeComment,
        CodeOperator,
        CodePunctuation,
        CodeProperty,
        CodeDirective,
    };

    enum class Metric : std::uint8_t {
        ControlHeight,
        ControlRadius,
        ControlPaddingX,
        ControlPaddingY,
        ItemSpacing,
        PanelPadding,
        BorderWidth,
        FocusWidth,
        ScrollbarSize,
        ScrollbarGap,
        ScrollbarInset,
        IconSize,
        ChoiceSize,
        SliderTrackHeight,
        SliderKnobSize,
        ToggleWidth,
        ToggleHeight,
        ProgressHeight,
        BadgePaddingX,
        BadgePaddingY,
        TabPaddingX,
        ListRowHeight,
        DialogWidth,
        ToastWidth,
        TooltipWidth,
        SettingsLabelWidth,
        CaretWidth,
        CircularProgressSize,
        CircularProgressThickness,
        SlotSize,
        WindowTitleHeight,
        PageIndicatorSize,
        CellRadius,
        RefreshDistance,
        ToggleKnobInset,
        TransitionDuration,
        ToastLimit,
        ToastRadius,
        ToastPeek,
        ToneBarWidth,
        PanelRadius,
        ContentSpacing,
        FocusGap,
        DisabledOpacity,
        TooltipDelay,
        LongPressDuration,
        ShadowSize,
        ShadowOffset,
        ChipHeight,
        StrokeWidth,
        RowPadding,
        CheckRadius,
        MenuPadding,
        SplitterSize,
        ScrollLine,
        ReadingWidth,
        ScrollFade,
        SliderValueWidth,
        ChipRadius,
        GlassBlur,
        GlassSaturation,
        GlassRim,
        GlassRefraction,
        OverlayBlur,
        OverlayOpacity,
    };

    enum class Font : std::uint8_t {
        Body,
        Caption,
        Button,
        Heading,
        Title,
        Monospace,
    };

    // Surfaces a theme may paint with images instead of flat colors, such as the wooden panels and ribbons of a textured game theme.
    enum class Surface : std::uint8_t {
        Panel,
        Card,
        Dialog,
        Tooltip,
        Toast,
        Banner,
        Button,
        ButtonHover,
        ButtonPressed,
        ButtonPrimary,
        ButtonPrimaryHover,
        ButtonPrimaryPressed,
        ButtonDestructive,
        ButtonDestructiveHover,
        ButtonDestructivePressed,
        Field,
        FieldFocused,
        Check,
        CheckChecked,
        Radio,
        RadioSelected,
        Track,
        TrackFill,
        Knob,
        Tab,
        TabSelected,
        Chip,
        ChipSelected,
        Badge,
        StickBase,
        StickKnob,
        TouchButton,
        TouchButtonPressed,
        Segment,
        SegmentSelected,
        Menu,
        Window,
        TitleBar,
        Close,
        CloseHover,
        ClosePressed,
        Slot,
        SlotHighlighted,
        Cell,
        CellHover,
        CellPressed,
        CellSelected,
        Scrollbar,
        ScrollbarHover,
        ScrollbarTrack,
        FocusRing,
    };

    // The interactions a theme may give a sound: a press of a button or of an item, a move of the focus with the keyboard, a gamepad or a remote, a choice that changes, such as a checkbox, a toggle or a radio group, a step of a slider or a stepper, and an edit of the text of a field.
    enum class Sound : std::uint8_t {
        Press,
        Focus,
        Toggle,
        Step,
        Type,
    };

    // The lengths that styles name as tokens: the steps of the spacing, such as `space.medium`, and of the corner radii, such as `radius.large`.
    enum class Length : std::uint8_t {
        SpaceNone,
        SpaceExtraSmall,
        SpaceSmall,
        SpaceMedium,
        SpaceLarge,
        SpaceExtraLarge,
        RadiusNone,
        RadiusSmall,
        RadiusMedium,
        RadiusLarge,
        RadiusExtraLarge,
        RadiusFull,
    };

    // The durations, easings and springs of motion, which styles and theme changes name as `motion.medium`, `motion.standard` or `motion.snappy`.
    enum class Duration : std::uint8_t {
        Short,
        Medium,
        Long,
    };
    enum class Easing : std::uint8_t {
        Standard,
        Emphasized,
        Decelerate,
        Accelerate,
    };
    enum class Spring : std::uint8_t {
        Snappy,
        Bouncy,
    };

    // The steps of the type scale, which a font of a style names as `type.titleLarge`, each in a family of text that the text scale of the system grows by its own curve.
    enum class TypeRole : std::uint8_t {
        DisplayLarge,
        DisplayMedium,
        DisplaySmall,
        HeadlineLarge,
        HeadlineMedium,
        HeadlineSmall,
        TitleLarge,
        TitleMedium,
        TitleSmall,
        BodyLarge,
        BodyMedium,
        BodySmall,
        LabelLarge,
        LabelMedium,
        LabelSmall,
        CaptionLarge,
        CaptionMedium,
        CaptionSmall,
    };

    // How tight the controls of the theme sit: their heights and the gaps between them shrink in `compact` and grow in `comfortable`.
    enum class Density : std::uint8_t {
        Compact,
        Standard,
        Comfortable,
    };

    // A color of the palette that a color names as `palette.` followed by its name, such as `palette.blue.500`, which takes its value from the theme around the node.
    struct PaletteColor {
        std::string name;

        friend bool operator==(const PaletteColor&, const PaletteColor&) = default;
    };

    // One shadow of a level of elevation in UI units, in the color of a theme role with its alpha times the opacity.
    struct Cast {
        float x = 0.0F;
        float y = 0.0F;
        float blur = 0.0F;
        float spread = 0.0F;
        float opacity = 0.0F;
        Color color = Color::Shadow;

        friend bool operator==(const Cast&, const Cast&) = default;
    };

    // A level of elevation: a sharp key shadow, a soft ambient one and the share of the color `surfaceTint` laid over the background of a surface at that level, which dark themes use more than shadows.
    struct Elevation {
        Cast key;
        Cast ambient;
        float tint = 0.0F;

        friend bool operator==(const Elevation&, const Elevation&) = default;
    };

    // A cubic Bézier easing through (0, 0), (x1, y1), (x2, y2) and (1, 1).
    struct Bezier {
        float x1 = 0.0F;
        float y1 = 0.0F;
        float x2 = 1.0F;
        float y2 = 1.0F;

        friend bool operator==(const Bezier&, const Bezier&) = default;
    };

    // A spring by its stiffness, its damping and the mass it moves.
    struct SpringValues {
        float stiffness = 1.0F;
        float damping = 0.0F;
        float mass = 1.0F;

        friend bool operator==(const SpringValues&, const SpringValues&) = default;
    };

    // A step of the type scale: its font, a font role or a family that the UI registered, its size in UI units, its weight from 100 to 900, where 600 and heavier draw bold, and whether it is italic.
    struct TypeStyle {
        std::string font = "default";
        float size = 26.0F;
        int weight = 400;
        bool italic = false;

        [[nodiscard]] bool isBold() const noexcept {
            return weight >= kBoldWeight;
        }

        friend bool operator==(const TypeStyle&, const TypeStyle&) = default;
    };

    // The system color that a color role takes while the system forces its colors, with the share of its alpha that the role keeps.
    struct ForcedColor {
        platform::SystemColors::Role color = platform::SystemColors::Role::Canvas;
        float alpha = 1.0F;

        friend bool operator==(const ForcedColor&, const ForcedColor&) = default;
    };

    // The font a role draws with, the size of its em square, the style of its face, where a font without a face for the style draws with its regular face, and whether its letters join into ligatures.
    struct FontStyle {
        std::string font = "default";
        float size = 26.0F;
        bool bold = false;
        bool italic = false;
        bool ligatures = true;

        friend bool operator==(const FontStyle&, const FontStyle&) = default;
    };

    // A nine-slice image drawn in place of a flat surface. Borders keep their texture size times the scale, and the padding moves content away from thick borders. An SVG document takes the place of the texture through `vector`, with its regions in the units of the document, and the whole document cut by `borders` when `whole` is set, since its size is known only once it loads.
    struct Image {
        graphics2d::NineSlice2D slice;
        float scale = 1.0F;
        math::Insets padding;
        math::Color tint = math::Color::white();
        bool colorize = false;
        std::string vector;
        math::Insets borders;
        bool whole = false;
    };

    // The sound an interaction plays: a sound file of the package `content/` folder, the audio bus it plays through, its volume and the shortest time in seconds between two plays of its interaction.
    struct Cue {
        std::string sound;
        std::string bus = "ui";
        float volume = 1.0F;
        float interval = 0.05F;
    };

    // Loads the texture of a theme image from a path relative to the package `content/` folder, or answers nothing for a vector image, which rasters while it draws.
    using TextureLoader = std::function<std::optional<graphics::Texture>(std::string_view path, graphics::Texture::Options options)>;

    static constexpr std::size_t kColorCount = static_cast<std::size_t>(Color::CodeDirective) + 1;
    static constexpr std::size_t kMetricCount = static_cast<std::size_t>(Metric::OverlayOpacity) + 1;
    static constexpr std::size_t kFontCount = static_cast<std::size_t>(Font::Monospace) + 1;

    static constexpr std::size_t kSurfaceCount = static_cast<std::size_t>(Surface::FocusRing) + 1;
    static constexpr std::size_t kSoundCount = static_cast<std::size_t>(Sound::Type) + 1;
    static constexpr std::size_t kLengthCount = static_cast<std::size_t>(Length::RadiusFull) + 1;
    static constexpr std::size_t kElevationCount = 6;
    static constexpr std::size_t kDurationCount = static_cast<std::size_t>(Duration::Long) + 1;
    static constexpr std::size_t kEasingCount = static_cast<std::size_t>(Easing::Accelerate) + 1;
    static constexpr std::size_t kSpringCount = static_cast<std::size_t>(Spring::Bouncy) + 1;
    static constexpr std::size_t kTypeRoleCount = static_cast<std::size_t>(TypeRole::CaptionSmall) + 1;
    static constexpr int kBoldWeight = 600;
    static constexpr int kLightestWeight = 100;
    static constexpr int kHeaviestWeight = 900;

    // The length tokens by the names that styles and theme files write, such as `space.small`.
    class LengthTokens final : public core::EnumTable<Length, LengthTokens> {
      public:
        static constexpr std::array<Entry, kLengthCount> kNames{{{"space.none", Value::SpaceNone}, {"space.extraSmall", Value::SpaceExtraSmall}, {"space.small", Value::SpaceSmall}, {"space.medium", Value::SpaceMedium}, {"space.large", Value::SpaceLarge}, {"space.extraLarge", Value::SpaceExtraLarge}, {"radius.none", Value::RadiusNone}, {"radius.small", Value::RadiusSmall}, {"radius.medium", Value::RadiusMedium}, {"radius.large", Value::RadiusLarge}, {"radius.extraLarge", Value::RadiusExtraLarge}, {"radius.full", Value::RadiusFull}}};
    };

    // The prefixes of the token names that styles write, which the name of the token follows.
    static constexpr std::string_view kPalettePrefix = "palette.";
    static constexpr std::string_view kTypePrefix = "type.";
    static constexpr std::string_view kElevationPrefix = "elevation.";
    static constexpr std::string_view kMotionPrefix = "motion.";

    // The name of the theme of the windows of the debug tools, which no theme of an app takes.
    static constexpr std::string_view kDebugName = "debug";

    // The tokens of a theme as one set: every color role, metric, font role, surface, length, level of elevation and step of the type scale, and the palette as a whole. A node marks the tokens it reads in the set of its kind, and a change of the theme marks those it changes, so only the kinds that read a changed token draw again.
    class Tokens final {
      public:
        static constexpr std::size_t kMetricStart = kColorCount;
        static constexpr std::size_t kFontStart = kMetricStart + kMetricCount;
        static constexpr std::size_t kSurfaceStart = kFontStart + kFontCount;
        static constexpr std::size_t kLengthStart = kSurfaceStart + kSurfaceCount;
        static constexpr std::size_t kElevationStart = kLengthStart + kLengthCount;
        static constexpr std::size_t kTypeStart = kElevationStart + kElevationCount;
        static constexpr std::size_t kPalette = kTypeStart + kTypeRoleCount;
        static constexpr std::size_t kCount = kPalette + 1;

        void add(Color role) noexcept {
            bits.set(static_cast<std::size_t>(role));
        }
        void add(Metric role) noexcept {
            bits.set(kMetricStart + static_cast<std::size_t>(role));
        }
        void add(Font role) noexcept {
            bits.set(kFontStart + static_cast<std::size_t>(role));
        }
        void add(Surface role) noexcept {
            bits.set(kSurfaceStart + static_cast<std::size_t>(role));
        }
        void add(Length token) noexcept {
            bits.set(kLengthStart + static_cast<std::size_t>(token));
        }
        void add(TypeRole role) noexcept {
            bits.set(kTypeStart + static_cast<std::size_t>(role));
        }
        void addElevation(std::size_t level) noexcept {
            bits.set(kElevationStart + std::min(level, kElevationCount - 1));
        }

        // Marks a token by its place in the set, such as `kPalette`.
        void add(std::size_t index) noexcept {
            bits.set(index);
        }

        [[nodiscard]] bool has(Color role) const noexcept {
            return bits.test(static_cast<std::size_t>(role));
        }
        [[nodiscard]] bool has(Metric role) const noexcept {
            return bits.test(kMetricStart + static_cast<std::size_t>(role));
        }
        [[nodiscard]] bool any() const noexcept {
            return bits.any();
        }
        [[nodiscard]] bool intersects(const Tokens& other) const noexcept {
            return (bits & other.bits).any();
        }

        // The tokens that take room in layout, the metrics, fonts, surfaces with their padding, lengths and steps of the type scale, while colors, elevation and the palette only paint.
        [[nodiscard]] Tokens getLayout() const noexcept;

        Tokens& operator|=(const Tokens& other) noexcept {
            bits |= other.bits;
            return *this;
        }

        friend bool operator==(const Tokens&, const Tokens&) = default;

      private:
        std::bitset<kCount> bits;
    };

    // What changes from one theme to another: the tokens whose values differ, the kinds whose component styles differ, whether any class differs, whether a style that differs takes room or sets theme roles, and whether the filter of the pictures differs, which loads every picture again.
    struct Changes {
        Tokens tokens;
        std::vector<std::string> kinds{};
        bool classes = false;
        bool layout = false;
        bool images = false;

        [[nodiscard]] bool isEmpty() const noexcept {
            return !tokens.any() && kinds.empty() && !classes && !images;
        }
    };

    // The built-in themes. The dark and light themes name their high contrast variants, which keep their metrics and fonts with colors of stronger contrast.
    [[nodiscard]] static Theme dark();
    [[nodiscard]] static Theme light();
    [[nodiscard]] static Theme darkHighContrast();
    [[nodiscard]] static Theme lightHighContrast();

    // The theme of the windows of the debug tools, dark, translucent and denser than the dark theme, which no app replaces and no setting of the system turns into another.
    [[nodiscard]] static Theme debug();

    // Reads a theme on top of a base theme. The JSON holds `name`, optional `palette`, `colors`, `metrics`, `fonts`, `fontFiles`, `surfaces`, `sounds`, `tokens`, `components`, `classes`, `forcedColors`, `imageFilter`, `scrollPhysics` and `highContrast`, as `tools/haylen/schemas/theme.schema.json` describes: `palette` holds raw colors that colors name as `palette.blue.500`, `tokens` the spacing, radii, elevation, motion, type scale and density, `components` maps a kind to its style with the styles of its variants in `variants`, `classes` maps a class name to its style, `forcedColors` maps color roles to the system colors they take while the system forces its colors, `highContrast` names the theme to use while the system asks for higher contrast, or is `false` to keep this one, and `fontFiles` maps font names to TrueType files the caller registers before drawing.
    [[nodiscard]] static Theme fromJson(const core::JsonReader& document, const Theme& base, const TextureLoader& loadTexture);

    // The keys of an image of a surface, which theme files and styles share.
    static constexpr std::array<std::string_view, 10> kImageKeys{"image", "source", "slice", "pieces", "scale", "padding", "tint", "colorize", "filter", "fill"};

    // Read an image of a surface and a cue of a sound, as theme files and styles write them.
    [[nodiscard]] static Image readImage(const core::JsonReader& value, const TextureLoader& loadTexture);
    [[nodiscard]] static Cue readCue(const core::JsonReader& value);

    // The role that a key of a section of a theme or a style names. A key that names none fails as an unknown key.
    [[nodiscard]] static Color readColorKey(const core::JsonReader& section, std::string_view key);
    [[nodiscard]] static Metric readMetricKey(const core::JsonReader& section, std::string_view key);

    [[nodiscard]] static std::optional<Color> colorFromName(std::string_view value) noexcept;
    [[nodiscard]] static std::string_view colorName(Color value) noexcept;
    [[nodiscard]] static std::optional<Metric> metricFromName(std::string_view value) noexcept;

    // The family of text whose curve the text scale of the system grows a font role or a step of the type scale by.
    // The font whose line a metric holds, such as the body text of `listRowHeight`, or nothing for a metric that holds no text.
    [[nodiscard]] static std::optional<Font> findLineFont(Metric role) noexcept;
    [[nodiscard]] static platform::TextCurve::Family getFamily(Font role) noexcept;
    [[nodiscard]] static platform::TextCurve::Family getFamily(TypeRole role) noexcept;

    // What changes from one theme to the other.
    [[nodiscard]] static Changes compare(const Theme& from, const Theme& to);

    // The theme a share of the way from one theme to the other, where colors move through the Oklab space with premultiplied alpha, numbers move along the line between them, and values that do not move, such as fonts, images, sounds, component styles and classes, switch halfway. The palette holds the colors of both themes, so a color that only one of them holds keeps its value. A share of 1 gives a theme equal to the other.
    [[nodiscard]] static Theme lerp(const Theme& from, const Theme& to, float share);

    // The level of elevation a share of the way from one level to the other.
    [[nodiscard]] static Elevation lerpElevation(const Elevation& from, const Elevation& to, float share) noexcept;

    // Gives every color role the system color that `forcedColors` maps it to, with its share of alpha, while the system forces its colors.
    void applyForcedColors(const platform::SystemColors& system) noexcept;

    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }
    [[nodiscard]] math::Color getColor(Color role) const noexcept {
        return colors[static_cast<std::size_t>(role)];
    }
    // Returns a metric, which the density scales when it is the height of a control or a gap between controls.
    [[nodiscard]] float getMetric(Metric role) const noexcept {
        const auto index = static_cast<std::size_t>(role);
        return kDensityMetrics.test(index) ? metrics[index] * densityScale : metrics[index];
    }
    [[nodiscard]] const FontStyle& getFont(Font role) const noexcept {
        return fonts[static_cast<std::size_t>(role)];
    }
    [[nodiscard]] const Image* getSurface(Surface role) const noexcept;

    // Returns a color of the palette by its name without the prefix, such as `blue.500`, or null for a name the palette does not hold.
    [[nodiscard]] const math::Color* findPaletteColor(std::string_view paletteName) const noexcept;
    [[nodiscard]] const std::map<std::string, math::Color, std::less<>>& getPalette() const noexcept {
        return palette;
    }
    void setPaletteColor(std::string paletteName, math::Color value);

    [[nodiscard]] float getLength(Length token) const noexcept {
        return lengths[static_cast<std::size_t>(token)];
    }
    void setLength(Length token, float value);

    // A level of elevation from 0 to 5, or nothing for a level the theme leaves to the metrics `shadowSize` and `shadowOffset`, which cast one shadow that grows with the level.
    [[nodiscard]] const std::optional<Elevation>& getElevation(std::size_t level) const noexcept {
        return elevations[std::min(level, kElevationCount - 1)];
    }
    void setElevation(std::size_t level, std::optional<Elevation> value);

    [[nodiscard]] float getDuration(Duration token) const noexcept {
        return durations[static_cast<std::size_t>(token)];
    }
    [[nodiscard]] const Bezier& getEasing(Easing token) const noexcept {
        return easings[static_cast<std::size_t>(token)];
    }
    [[nodiscard]] const SpringValues& getSpring(Spring token) const noexcept {
        return springs[static_cast<std::size_t>(token)];
    }
    void setDuration(Duration token, float seconds);
    void setEasing(Easing token, Bezier value);
    void setSpring(Spring token, SpringValues value);

    [[nodiscard]] const TypeStyle& getType(TypeRole role) const noexcept {
        return typeScale[static_cast<std::size_t>(role)];
    }
    void setType(TypeRole role, TypeStyle value);

    [[nodiscard]] Density getDensity() const noexcept {
        return density;
    }
    void setDensity(Density value) noexcept;

    [[nodiscard]] const ForcedColor& getForcedColor(Color role) const noexcept {
        return forcedColors[static_cast<std::size_t>(role)];
    }
    void setForcedColor(Color role, ForcedColor value);

    // Returns the sound of an interaction, or null for an interaction that plays nothing, which is every interaction of the built-in themes.
    [[nodiscard]] const Cue* getSound(Sound role) const noexcept;

    [[nodiscard]] const std::map<std::string, std::string, std::less<>>& getFontFiles() const noexcept {
        return fontFiles;
    }

    // The name of the theme the UI draws with instead of this one while the system asks for higher contrast, or empty to keep this one.
    [[nodiscard]] const std::string& getHighContrast() const noexcept {
        return highContrast;
    }
    void setHighContrast(std::string value) {
        highContrast = std::move(value);
    }

    // Takes the transparency out of the colors of the surfaces, the window, panels, raised surfaces, tooltips and glass, which the UI draws while the system asks for reduced transparency, so a glass surface draws as a plain surface of its tint.
    void makeSurfacesOpaque() noexcept;

    // The filter that the pictures of components, such as images, icons and image buttons, load with.
    [[nodiscard]] graphics::Texture::Filter getImageFilter() const noexcept {
        return imageFilter;
    }

    void setColor(Color role, math::Color value) noexcept {
        colors[static_cast<std::size_t>(role)] = value;
    }
    void setMetric(Metric role, float value);
    void setFont(Font role, FontStyle value);
    void setSurface(Surface role, std::optional<Image> value);

    // Throws `std::invalid_argument` for a cue without a sound file or a bus, or with a volume or an interval that is negative or not finite.
    void setSound(Sound role, std::optional<Cue> value);

    void setImageFilter(graphics::Texture::Filter value) noexcept {
        imageFilter = value;
    }

    // The physics that the areas that scroll take unless they name their own with `scrollPhysics`.
    [[nodiscard]] ScrollPhysics getScrollPhysics() const noexcept {
        return scrollPhysics;
    }
    void setScrollPhysics(ScrollPhysics value) noexcept {
        scrollPhysics = value;
    }

    // The style of a kind, such as `button`, or of one of its variants, such as `primary`, over the defaults of the kind, or null when the theme gives none.
    [[nodiscard]] const ComponentStyle* findComponentStyle(std::string_view kind, std::string_view variant) const noexcept;
    void setComponentStyle(std::string_view kind, std::string_view variant, std::shared_ptr<const ComponentStyle> style);

    // The style of a class that nodes name with `class`, or null when the theme gives none.
    [[nodiscard]] const ComponentStyle* findClass(std::string_view className) const noexcept;
    void setClass(std::string className, std::shared_ptr<const ComponentStyle> style);

    using NamedStyles = std::map<std::string, std::shared_ptr<const ComponentStyle>, std::less<>>;

    // The style of a kind and the styles of its variants by their names.
    struct KindStyles {
        std::shared_ptr<const ComponentStyle> style;
        NamedStyles variants;

        // Reads the styles that a kind added while the app runs brings: nothing, or an object with the `style` of the kind and its `variants` by name, in the form of the component styles of a theme. Throws `std::invalid_argument` for any other value.
        [[nodiscard]] static KindStyles fromJson(const core::Json& styles, std::string_view kind);

      private:
        static void readVariants(const core::Json& variants, const std::string& kind, KindStyles& read);
    };

    // The styles of the kinds by their names, and the styles of the classes.
    [[nodiscard]] const std::map<std::string, KindStyles, std::less<>>& getComponentStyles() const noexcept {
        return componentStyles;
    }
    [[nodiscard]] const NamedStyles& getClasses() const noexcept {
        return classes;
    }

  private:
    // A color role with its name and its colors in the dark and light themes and in their high contrast variants, as `0xRRGGBBAA`.
    struct ColorRole {
        std::string_view name;
        std::uint32_t dark = 0;
        std::uint32_t light = 0;
        std::uint32_t darkHighContrast = 0;
        std::uint32_t lightHighContrast = 0;
    };

    // A metric with its name and its value in the built-in themes, which suits the 1920 by 1080 design resolution the engine uses by default.
    struct MetricRole {
        std::string_view name;
        float value = 0.0F;
    };

    // clang-format off
    static constexpr std::array<ColorRole, kColorCount> kColorRoles{{
        {"background", 0x101418FF, 0xDDE2ECFF, 0x000000FF, 0xFFFFFFFF},
        {"window", 0x1B1E2BFF, 0xF4F5F9FF, 0x000000FF, 0xFFFFFFFF},
        {"panel", 0x232739FF, 0xFFFFFFFF, 0x000000FF, 0xFFFFFFFF},
        {"raised", 0x2C3147FF, 0xFFFFFFFF, 0x101010FF, 0xFFFFFFFF},
        {"tooltip", 0x0F111AFF, 0x1B1E2BFF, 0x000000FF, 0x000000FF},
        {"overlay", 0x000000A0, 0x00000066, 0x000000D0, 0x000000A0},
        {"shadow", 0x00000066, 0x1B1E2B29, 0x00000066, 0x00000040},
        {"hover", 0xFFFFFF14, 0x0000000F, 0xFFFFFF33, 0x0000001F},
        {"pressed", 0xFFFFFF24, 0x0000001F, 0xFFFFFF4D, 0x00000033},
        {"selection", 0x4C7DFF40, 0x4C7DFF33, 0xFFD60A66, 0x0040C04D},
        {"focus", 0x7AA2FFFF, 0x3A66E0FF, 0xFFD60AFF, 0x0040C0FF},
        {"caret", 0x7AA2FFFF, 0x3A66E0FF, 0xFFD60AFF, 0x0040C0FF},
        {"border", 0x3A4058FF, 0xD6D9E4FF, 0xFFFFFFFF, 0x000000FF},
        {"borderStrong", 0x525A7AFF, 0xB3B8CCFF, 0xFFFFFFFF, 0x000000FF},
        {"scrollbar", 0x3A4058FF, 0xC9CDDBFF, 0xC0C0C0FF, 0x404040FF},
        {"scrollbarHover", 0x525A7AFF, 0xA9AEC2FF, 0xFFFFFFFF, 0x000000FF},
        {"scrollbarTrack", 0x0000004D, 0x00000014, 0xFFFFFF33, 0x00000026},
        {"track", 0x3A4058FF, 0xCDD1DDFF, 0x8A8A8AFF, 0x6A6A6AFF},
        {"knob", 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF},
        {"text", 0xE8EAF2FF, 0x1B1E2BFF, 0xFFFFFFFF, 0x000000FF},
        {"textMuted", 0xA3A8BFFF, 0x5C6380FF, 0xE6E6E6FF, 0x1F1F1FFF},
        {"textDisabled", 0x6A7090FF, 0xA3A8BFFF, 0xA0A0A0FF, 0x5E5E5EFF},
        {"onTooltip", 0xE8EAF2FF, 0xF4F5F9FF, 0xFFFFFFFF, 0xFFFFFFFF},
        {"accent", 0x4C7DFFFF, 0x3A66E0FF, 0x9EC3FFFF, 0x0038B0FF},
        {"accentHover", 0x6690FFFF, 0x4C7DFFFF, 0xC2DAFFFF, 0x0048D0FF},
        {"accentStrong", 0x3A66E0FF, 0x2C52C0FF, 0x7AACFFFF, 0x002A88FF},
        {"onAccent", 0xFFFFFFFF, 0xFFFFFFFF, 0x000000FF, 0xFFFFFFFF},
        {"accentBackground", 0x4C7DFF26, 0x3A66E01F, 0x9EC3FF40, 0x0038B026},
        {"accentText", 0x8FB0FFFF, 0x2C52C0FF, 0xB8D3FFFF, 0x002A88FF},
        {"success", 0x3DBE7AFF, 0x2E9E62FF, 0x5EE39AFF, 0x0B6B38FF},
        {"onSuccess", 0xFFFFFFFF, 0xFFFFFFFF, 0x000000FF, 0xFFFFFFFF},
        {"successBackground", 0x3DBE7A26, 0x2E9E621F, 0x5EE39A40, 0x0B6B3826},
        {"successText", 0x6FDCA0FF, 0x1F7A49FF, 0x8CF0B8FF, 0x0B5A30FF},
        {"warning", 0xF2B23AFF, 0xD9941CFF, 0xFFD36BFF, 0x7A4D00FF},
        {"onWarning", 0x1B1E2BFF, 0xFFFFFFFF, 0x000000FF, 0xFFFFFFFF},
        {"warningBackground", 0xF2B23A26, 0xD9941C1F, 0xFFD36B40, 0x7A4D0026},
        {"warningText", 0xF7CB70FF, 0x9A6508FF, 0xFFE19AFF, 0x6A4300FF},
        {"danger", 0xE5534BFF, 0xD0433BFF, 0xFF8A84FF, 0x9E1C14FF},
        {"dangerHover", 0xEE6B64FF, 0xE5534BFF, 0xFFA8A3FF, 0xB3261EFF},
        {"dangerStrong", 0xC8423BFF, 0xB0352EFF, 0xFF6B63FF, 0x80140EFF},
        {"onDanger", 0xFFFFFFFF, 0xFFFFFFFF, 0x000000FF, 0xFFFFFFFF},
        {"dangerBackground", 0xE5534B26, 0xD0433B1F, 0xFF8A8440, 0x9E1C1426},
        {"dangerText", 0xFF8A84FF, 0xA8322BFF, 0xFFB0ACFF, 0x8A1810FF},
        {"information", 0x3AA8E0FF, 0x2A8CC0FF, 0x7FD1FFFF, 0x0B5480FF},
        {"onInformation", 0xFFFFFFFF, 0xFFFFFFFF, 0x000000FF, 0xFFFFFFFF},
        {"informationBackground", 0x3AA8E026, 0x2A8CC01F, 0x7FD1FF40, 0x0B548026},
        {"informationText", 0x7FCBF2FF, 0x1D6A93FF, 0xA8E0FFFF, 0x0A4A70FF},
        {"glass", 0x1B1E2B8C, 0xFFFFFF8C, 0x000000E6, 0xFFFFFFE6},
        {"surfaceTint", 0x4C7DFFFF, 0x3A66E0FF, 0x9EC3FFFF, 0x0038B0FF},
        {"codeKeyword", 0xB48CF2FF, 0x7A3FD1FF, 0xD2B4FFFF, 0x5A1FB0FF},
        {"codeType", 0xE8C46AFF, 0x9A6A00FF, 0xFFE08AFF, 0x6B4A00FF},
        {"codeFunction", 0x5FA8F5FF, 0x1F5FC4FF, 0x9CCBFFFF, 0x0038B0FF},
        {"codeConstant", 0xF09A5CFF, 0xB4530FFF, 0xFFBE8AFF, 0x8A3A00FF},
        {"codeNumber", 0xF09A5CFF, 0xB4530FFF, 0xFFBE8AFF, 0x8A3A00FF},
        {"codeString", 0x8CCB6EFF, 0x3B7F1EFF, 0xB5F59AFF, 0x1E5C00FF},
        {"codeEscape", 0x4FC6C0FF, 0x0A7F7AFF, 0x8AF0EAFF, 0x005E5AFF},
        {"codeComment", 0x7C8499FF, 0x6B7385FF, 0xB8C0D0FF, 0x404858FF},
        {"codeOperator", 0x4FC6C0FF, 0x0A7F7AFF, 0x8AF0EAFF, 0x005E5AFF},
        {"codePunctuation", 0xA9B1C6FF, 0x4A5266FF, 0xE0E6F2FF, 0x202838FF},
        {"codeProperty", 0xEE7A84FF, 0xB3303EFF, 0xFFAAB2FF, 0x8A0018FF},
        {"codeDirective", 0xB48CF2FF, 0x7A3FD1FF, 0xD2B4FFFF, 0x5A1FB0FF},
    }};
    static constexpr std::array<MetricRole, kMetricCount> kMetricRoles{{
        {"controlHeight", 64.0F},
        {"controlRadius", 12.0F},
        {"controlPaddingX", 24.0F},
        {"controlPaddingY", 12.0F},
        {"itemSpacing", 16.0F},
        {"panelPadding", 28.0F},
        {"borderWidth", 2.0F},
        {"focusWidth", 3.0F},
        {"scrollbarSize", 10.0F},
        {"scrollbarGap", 8.0F},
        {"scrollbarInset", 4.0F},
        {"iconSize", 36.0F},
        {"choiceSize", 36.0F},
        {"sliderTrackHeight", 10.0F},
        {"sliderKnobSize", 34.0F},
        {"toggleWidth", 72.0F},
        {"toggleHeight", 38.0F},
        {"progressHeight", 22.0F},
        {"badgePaddingX", 14.0F},
        {"badgePaddingY", 4.0F},
        {"tabPaddingX", 24.0F},
        {"listRowHeight", 64.0F},
        {"dialogWidth", 760.0F},
        {"toastWidth", 560.0F},
        {"tooltipWidth", 520.0F},
        {"settingsLabelWidth", 420.0F},
        {"caretWidth", 2.0F},
        {"circularProgressSize", 72.0F},
        {"circularProgressThickness", 8.0F},
        {"slotSize", 96.0F},
        {"windowTitleHeight", 56.0F},
        {"pageIndicatorSize", 14.0F},
        {"cellRadius", 12.0F},
        {"refreshDistance", 120.0F},
        {"toggleKnobInset", 4.0F},
        {"transitionDuration", 0.15F},
        {"toastLimit", 3.0F},
        {"toastRadius", 999.0F},
        {"toastPeek", 14.0F},
        {"toneBarWidth", 6.0F},
        {"panelRadius", 16.0F},
        {"contentSpacing", 12.0F},
        {"focusGap", 3.0F},
        {"disabledOpacity", 0.5F},
        {"tooltipDelay", 0.5F},
        {"longPressDuration", 0.5F},
        {"shadowSize", 24.0F},
        {"shadowOffset", 6.0F},
        {"chipHeight", 48.0F},
        {"strokeWidth", 2.0F},
        {"rowPadding", 16.0F},
        {"checkRadius", 8.0F},
        {"menuPadding", 8.0F},
        {"splitterSize", 10.0F},
        {"scrollLine", 64.0F},
        {"readingWidth", 880.0F},
        {"scrollFade", 32.0F},
        {"sliderValueWidth", 96.0F},
        {"chipRadius", 999.0F},
        {"glassBlur", 24.0F},
        {"glassSaturation", 1.6F},
        {"glassRim", 0.5F},
        {"glassRefraction", 10.0F},
        {"overlayBlur", 0.0F},
        {"overlayOpacity", 1.0F},
    }};
    // clang-format on
    static constexpr std::array<float, kFontCount> kFontSizes{26.0F, 20.0F, 26.0F, 32.0F, 48.0F, 18.0F};

    // The colors, metrics and font sizes in which the debug theme differs from the dark theme.
    struct DebugColor {
        Color role = Color::Window;
        std::uint32_t value = 0;
    };
    struct DebugMetric {
        Metric role = Metric::ControlHeight;
        float value = 0.0F;
    };

    // clang-format off
    static constexpr std::array<DebugColor, 14> kDebugColors{{
        {Color::Window, 0x0B0F18E6},
        {Color::Panel, 0x0B0F18E6},
        {Color::Raised, 0x121A29F0},
        {Color::Tooltip, 0x0F1420F5},
        {Color::Border, 0xFFFFFF1F},
        {Color::BorderStrong, 0xFFFFFF33},
        {Color::Hover, 0xFFFFFF24},
        {Color::Pressed, 0xFFFFFF33},
        {Color::Text, 0xE8F0FFFF},
        {Color::TextMuted, 0x99A6BDFF},
        {Color::Accent, 0x7ABDFFFF},
        {Color::AccentText, 0x7ABDFFFF},
        {Color::WarningText, 0xF7CC70FF},
        {Color::DangerText, 0xFF8A85FF},
    }};
    static constexpr std::array<DebugMetric, 16> kDebugMetrics{{
        {Metric::ControlHeight, 40.0F},
        {Metric::ControlRadius, 6.0F},
        {Metric::ControlPaddingX, 10.0F},
        {Metric::ControlPaddingY, 5.0F},
        {Metric::ItemSpacing, 8.0F},
        {Metric::PanelPadding, 14.0F},
        {Metric::ListRowHeight, 36.0F},
        {Metric::WindowTitleHeight, 44.0F},
        {Metric::PanelRadius, 12.0F},
        {Metric::BorderWidth, 1.0F},
        {Metric::RowPadding, 8.0F},
        {Metric::ContentSpacing, 8.0F},
        {Metric::ChoiceSize, 24.0F},
        {Metric::ToggleWidth, 44.0F},
        {Metric::ToggleHeight, 24.0F},
        {Metric::IconSize, 24.0F},
    }};
    // clang-format on
    static constexpr std::array<float, kFontCount> kDebugFontSizes{22.0F, 18.0F, 22.0F, 24.0F, 32.0F, 18.0F};

    // The steps of the spacing and of the corner radii of the built-in themes, which follow the metrics `itemSpacing`, `controlRadius` and `panelRadius`.
    static constexpr std::array<float, kLengthCount> kLengths{0.0F, 4.0F, 8.0F, 16.0F, 24.0F, 40.0F, 0.0F, 6.0F, 12.0F, 16.0F, 28.0F, 9999.0F};
    static constexpr std::array<float, kDurationCount> kDurations{0.15F, 0.3F, 0.5F};
    static constexpr std::array<Bezier, kEasingCount> kEasings{{{0.2F, 0.0F, 0.0F, 1.0F}, {0.05F, 0.7F, 0.1F, 1.0F}, {0.0F, 0.0F, 0.2F, 1.0F}, {0.4F, 0.0F, 1.0F, 1.0F}}};
    static constexpr std::array<SpringValues, kSpringCount> kSprings{{{1500.0F, 77.5F, 1.0F}, {400.0F, 20.0F, 1.0F}}};
    static constexpr std::array<float, kTypeRoleCount> kTypeSizes{92.0F, 74.0F, 58.0F, 52.0F, 46.0F, 40.0F, 36.0F, 30.0F, 26.0F, 30.0F, 26.0F, 22.0F, 26.0F, 22.0F, 20.0F, 22.0F, 20.0F, 18.0F};
    static constexpr std::array<int, kTypeRoleCount> kTypeWeights{400, 400, 400, 400, 400, 400, 600, 600, 600, 400, 400, 400, 500, 500, 500, 400, 400, 400};

    // The share that each density scales the heights of controls and the gaps between them by, and the metrics it scales.
    static constexpr std::array<float, 3> kDensityScales{0.85F, 1.0F, 1.15F};
    static const std::bitset<kMetricCount> kDensityMetrics;

    // The system colors that the color roles take while the system forces its colors, unless a theme maps them otherwise: surfaces take the canvas, text its text, the accent and the tones the highlight, and shadows nothing.
    static const std::array<ForcedColor, kColorCount> kForcedColors;

    // The edges and the center of a nine-slice, the pieces a tiled image repeats, and the smallest size a copy of them may have.
    static constexpr std::array<std::size_t, 5> kTiledPieces{1, 3, 4, 5, 7};
    static constexpr float kMinTileSize = 1.0F;

    template <typename Enum, typename Table, typename Projection> [[nodiscard]] static std::optional<Enum> fromName(const Table& names, std::string_view value, Projection projection) noexcept;

    // A number of 0 or more, such as a metric, a size or a duration.
    [[nodiscard]] static float readAmount(const core::JsonReader& value);

    // A number above 0, such as the size of a font or the scale of a picture.
    [[nodiscard]] static float readPositive(const core::JsonReader& value);
    [[nodiscard]] static math::Insets readInsets(const core::JsonReader& value);
    [[nodiscard]] static math::Rect2D readRect(const core::JsonReader& value);
    static void checkTiles(const Image& image, const core::JsonReader& value);

    static void readColors(Theme& theme, const core::JsonReader& section);
    static void readMetrics(Theme& theme, const core::JsonReader& section);
    static void readFontFiles(Theme& theme, const core::JsonReader& section);
    static void readFonts(Theme& theme, const core::JsonReader& section);
    static void readSurfaces(Theme& theme, const core::JsonReader& section, const TextureLoader& loadTexture);
    static void readSounds(Theme& theme, const core::JsonReader& section);
    static void readComponents(Theme& theme, const core::JsonReader& section);
    static void readClasses(Theme& theme, const core::JsonReader& section);
    static void readPalette(Theme& theme, const core::JsonReader& section, const std::string& prefix);
    static void readTokens(Theme& theme, const core::JsonReader& section);
    static void readLengths(Theme& theme, const core::JsonReader& section, std::string_view group);
    static void readElevations(Theme& theme, const core::JsonReader& section);
    [[nodiscard]] static Cast readCast(const core::JsonReader& value, Cast cast);
    static void readMotion(Theme& theme, const core::JsonReader& section);
    static void readTypeScale(Theme& theme, const core::JsonReader& section);
    static void readForcedColors(Theme& theme, const core::JsonReader& section);

    // Reads a color of the theme file, a color such as `#FF2E7D32` or a color of the palette read before it, such as `palette.blue.500`.
    [[nodiscard]] static math::Color readThemeColor(const Theme& theme, const core::JsonReader& value);
    [[nodiscard]] static std::bitset<kMetricCount> makeDensityMetrics();
    [[nodiscard]] static std::array<ForcedColor, kColorCount> makeForcedColors();
    static void mapForced(std::array<ForcedColor, kColorCount>& mapped, std::initializer_list<Color> roles, platform::SystemColors::Role color, float alpha) noexcept;
    // What the nodes that take a style, or one of the styles by their names, work out again, which is nothing between styles read from the same table.
    [[nodiscard]] static Invalidation compareStyle(const std::shared_ptr<const ComponentStyle>& first, const std::shared_ptr<const ComponentStyle>& second);
    [[nodiscard]] static Invalidation compareStyles(const NamedStyles& first, const NamedStyles& second);
    [[nodiscard]] static bool isSameImage(const std::optional<Image>& first, const std::optional<Image>& second) noexcept;
    [[nodiscard]] static float lerpNumber(float from, float to, float share) noexcept;
    [[nodiscard]] static Cast lerpCast(const Cast& from, const Cast& to, float share) noexcept;

    std::string name;
    std::string highContrast;
    std::array<math::Color, kColorCount> colors{};
    std::array<float, kMetricCount> metrics{};
    std::array<FontStyle, kFontCount> fonts{};
    std::array<std::optional<Image>, kSurfaceCount> surfaces{};
    std::array<std::optional<Cue>, kSoundCount> sounds{};
    std::map<std::string, std::string, std::less<>> fontFiles;
    std::map<std::string, KindStyles, std::less<>> componentStyles;
    NamedStyles classes;
    graphics::Texture::Filter imageFilter = graphics::Texture::Filter::Nearest;
    ScrollPhysics scrollPhysics = ScrollPhysics::Platform;
    std::map<std::string, math::Color, std::less<>> palette;
    std::array<float, kLengthCount> lengths = kLengths;
    std::array<std::optional<Elevation>, kElevationCount> elevations{};
    std::array<float, kDurationCount> durations = kDurations;
    std::array<Bezier, kEasingCount> easings = kEasings;
    std::array<SpringValues, kSpringCount> springs = kSprings;
    std::array<TypeStyle, kTypeRoleCount> typeScale{};
    Density density = Density::Standard;

    // The share the density scales the metrics it reaches by, which a change of theme moves along with the other numbers.
    float densityScale = 1.0F;
    std::array<ForcedColor, kColorCount> forcedColors = kForcedColors;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Theme::Font> : EnumTable<haylen::ui::Theme::Font> {
    static constexpr std::array<Entry, 6> kNames{{
        {"body", Value::Body},
        {"caption", Value::Caption},
        {"button", Value::Button},
        {"heading", Value::Heading},
        {"title", Value::Title},
        {"monospace", Value::Monospace},
    }};
};

template <> struct EnumNames<haylen::ui::Theme::Surface> : EnumTable<haylen::ui::Theme::Surface> {
    static constexpr std::array<Entry, 51> kNames{{{"panel", Value::Panel}, {"card", Value::Card}, {"dialog", Value::Dialog}, {"tooltip", Value::Tooltip}, {"toast", Value::Toast}, {"banner", Value::Banner}, {"button", Value::Button}, {"buttonHover", Value::ButtonHover}, {"buttonPressed", Value::ButtonPressed}, {"buttonPrimary", Value::ButtonPrimary}, {"buttonPrimaryHover", Value::ButtonPrimaryHover}, {"buttonPrimaryPressed", Value::ButtonPrimaryPressed}, {"buttonDestructive", Value::ButtonDestructive}, {"buttonDestructiveHover", Value::ButtonDestructiveHover}, {"buttonDestructivePressed", Value::ButtonDestructivePressed}, {"field", Value::Field}, {"fieldFocused", Value::FieldFocused}, {"check", Value::Check}, {"checkChecked", Value::CheckChecked}, {"radio", Value::Radio}, {"radioSelected", Value::RadioSelected}, {"track", Value::Track}, {"trackFill", Value::TrackFill}, {"knob", Value::Knob}, {"tab", Value::Tab}, {"tabSelected", Value::TabSelected}, {"chip", Value::Chip}, {"chipSelected", Value::ChipSelected}, {"badge", Value::Badge}, {"stickBase", Value::StickBase}, {"stickKnob", Value::StickKnob}, {"touchButton", Value::TouchButton}, {"touchButtonPressed", Value::TouchButtonPressed}, {"segment", Value::Segment}, {"segmentSelected", Value::SegmentSelected}, {"menu", Value::Menu}, {"window", Value::Window}, {"titleBar", Value::TitleBar}, {"close", Value::Close}, {"closeHover", Value::CloseHover}, {"closePressed", Value::ClosePressed}, {"slot", Value::Slot}, {"slotHighlighted", Value::SlotHighlighted}, {"cell", Value::Cell}, {"cellHover", Value::CellHover}, {"cellPressed", Value::CellPressed}, {"cellSelected", Value::CellSelected}, {"scrollbar", Value::Scrollbar}, {"scrollbarHover", Value::ScrollbarHover}, {"scrollbarTrack", Value::ScrollbarTrack}, {"focusRing", Value::FocusRing}}};
};

template <> struct EnumNames<haylen::ui::Theme::Sound> : EnumTable<haylen::ui::Theme::Sound> {
    static constexpr std::array<Entry, 5> kNames{{{"press", Value::Press}, {"focus", Value::Focus}, {"toggle", Value::Toggle}, {"step", Value::Step}, {"type", Value::Type}}};
};

template <> struct EnumNames<haylen::ui::Theme::Duration> : EnumTable<haylen::ui::Theme::Duration> {
    static constexpr std::array<Entry, 3> kNames{{{"short", Value::Short}, {"medium", Value::Medium}, {"long", Value::Long}}};
};

template <> struct EnumNames<haylen::ui::Theme::Easing> : EnumTable<haylen::ui::Theme::Easing> {
    static constexpr std::array<Entry, 4> kNames{{{"standard", Value::Standard}, {"emphasized", Value::Emphasized}, {"decelerate", Value::Decelerate}, {"accelerate", Value::Accelerate}}};
};

template <> struct EnumNames<haylen::ui::Theme::Spring> : EnumTable<haylen::ui::Theme::Spring> {
    static constexpr std::array<Entry, 2> kNames{{{"snappy", Value::Snappy}, {"bouncy", Value::Bouncy}}};
};

template <> struct EnumNames<haylen::ui::Theme::TypeRole> : EnumTable<haylen::ui::Theme::TypeRole> {
    static constexpr std::array<Entry, 18> kNames{{{"displayLarge", Value::DisplayLarge}, {"displayMedium", Value::DisplayMedium}, {"displaySmall", Value::DisplaySmall}, {"headlineLarge", Value::HeadlineLarge}, {"headlineMedium", Value::HeadlineMedium}, {"headlineSmall", Value::HeadlineSmall}, {"titleLarge", Value::TitleLarge}, {"titleMedium", Value::TitleMedium}, {"titleSmall", Value::TitleSmall}, {"bodyLarge", Value::BodyLarge}, {"bodyMedium", Value::BodyMedium}, {"bodySmall", Value::BodySmall}, {"labelLarge", Value::LabelLarge}, {"labelMedium", Value::LabelMedium}, {"labelSmall", Value::LabelSmall}, {"captionLarge", Value::CaptionLarge}, {"captionMedium", Value::CaptionMedium}, {"captionSmall", Value::CaptionSmall}}};
};

template <> struct EnumNames<haylen::ui::Theme::Density> : EnumTable<haylen::ui::Theme::Density> {
    static constexpr std::array<Entry, 3> kNames{{{"compact", Value::Compact}, {"standard", Value::Standard}, {"comfortable", Value::Comfortable}}};
};

} // namespace haylen::core
