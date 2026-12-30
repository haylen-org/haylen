// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `2e72c2a9f9d8ca65268e020bbe5343cb004bd73c2fd77b5bbe25137d40d0d098`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

#ifdef __cplusplus
extern "C" {
#endif

// The interface of the engine, which the built-in plugin `haylen.ui` provides: the GUIs that the app mounts from trees of nodes, the themes that draw them and the navigation between the screens of the app.

// Where a GUI lays out its root: inside the safe area, over the whole visible screen, or inside the area of a node of another GUI, such as the middle between the bars of an app.
enum HaylenUiPlacement { HAYLEN_UI_PLACEMENT_SAFE = 0, HAYLEN_UI_PLACEMENT_SCREEN = 1, HAYLEN_UI_PLACEMENT_REGION = 2 };

// A state of a node that picks the styles of its parts, which a kind of a plugin reports as the bit `1 << value`.
enum HaylenUiNodeState { HAYLEN_UI_NODE_STATE_HOVERED = 0, HAYLEN_UI_NODE_STATE_PRESSED = 1, HAYLEN_UI_NODE_STATE_FOCUSED = 2, HAYLEN_UI_NODE_STATE_FOCUS_VISIBLE = 3, HAYLEN_UI_NODE_STATE_FOCUS_WITHIN = 4, HAYLEN_UI_NODE_STATE_SELECTED = 5, HAYLEN_UI_NODE_STATE_CHECKED = 6, HAYLEN_UI_NODE_STATE_INDETERMINATE = 7, HAYLEN_UI_NODE_STATE_EXPANDED = 8, HAYLEN_UI_NODE_STATE_DISABLED = 9, HAYLEN_UI_NODE_STATE_READ_ONLY = 10, HAYLEN_UI_NODE_STATE_INVALID = 11, HAYLEN_UI_NODE_STATE_EDITING = 12, HAYLEN_UI_NODE_STATE_EMPTY = 13, HAYLEN_UI_NODE_STATE_DRAGGING = 14, HAYLEN_UI_NODE_STATE_DROP_TARGET = 15, HAYLEN_UI_NODE_STATE_LOADING = 16 };

// A font of the theme by what it writes.
enum HaylenUiPainterFontRole { HAYLEN_UI_PAINTER_FONT_ROLE_BODY = 0, HAYLEN_UI_PAINTER_FONT_ROLE_CAPTION = 1, HAYLEN_UI_PAINTER_FONT_ROLE_BUTTON = 2, HAYLEN_UI_PAINTER_FONT_ROLE_HEADING = 3, HAYLEN_UI_PAINTER_FONT_ROLE_TITLE = 4, HAYLEN_UI_PAINTER_FONT_ROLE_MONOSPACE = 5 };

// Where the lines of a paragraph lie in the width of their bounds.
enum HaylenUiPainterTextAlignment { HAYLEN_UI_PAINTER_TEXT_ALIGNMENT_START = 0, HAYLEN_UI_PAINTER_TEXT_ALIGNMENT_CENTER = 1, HAYLEN_UI_PAINTER_TEXT_ALIGNMENT_END = 2 };

// A font of the theme as the node around it resolves it.
typedef struct HaylenUiPainterFont {
    HaylenStruct header;
    HaylenString family;
    float size;
    bool bold;
    bool italic;
} HaylenUiPainterFont;

// The id of the type of `HaylenUiPainterFont`, the hash of `haylen.ui.Painter.Font`.
static const uint64_t HAYLEN_UI_PAINTER_FONT_TYPE = 0x7C6190D15676481CULL;

// What the UI tells of a node that a kind makes.
typedef struct HaylenUiComponentKindNode {
    HaylenStruct header;
    HaylenString kind;
} HaylenUiComponentKindNode;

// The id of the type of `HaylenUiComponentKindNode`, the hash of `haylen.ui.ComponentKind.Node`.
static const uint64_t HAYLEN_UI_COMPONENT_KIND_NODE_TYPE = 0x6FD20FC3CEE9A74FULL;

// Where a screen stands in its transition.
typedef struct HaylenUiNavigationEffectFrame {
    HaylenStruct header;
    float distance;
    HaylenVec2 across;
    float below;
    bool above;
    bool reducedMotion;
} HaylenUiNavigationEffectFrame;

// The id of the type of `HaylenUiNavigationEffectFrame`, the hash of `haylen.ui.NavigationEffect.Frame`.
static const uint64_t HAYLEN_UI_NAVIGATION_EFFECT_FRAME_TYPE = 0x3F436218A8A6E13AULL;

// How the screen draws. Every field counts, so the pose of a screen where it rests has no offset, a scale of 1 on both axes, an opacity of 1 and a white tint.
typedef struct HaylenUiNavigationEffectPose {
    HaylenStruct header;
    HaylenVec2 offset;
    HaylenVec2 scale;
    float opacity;
    HaylenColor tint;
} HaylenUiNavigationEffectPose;

// The id of the type of `HaylenUiNavigationEffectPose`, the hash of `haylen.ui.NavigationEffect.Pose`.
static const uint64_t HAYLEN_UI_NAVIGATION_EFFECT_POSE_TYPE = 0x53CDCE5EBD5002E8ULL;

// How the person drags the surface toward where it closes.
enum HaylenUiPresentationStyleDrag { HAYLEN_UI_PRESENTATION_STYLE_DRAG_NONE = 0, HAYLEN_UI_PRESENTATION_STYLE_DRAG_DOWN = 1, HAYLEN_UI_PRESENTATION_STYLE_DRAG_START = 2, HAYLEN_UI_PRESENTATION_STYLE_DRAG_DETENTS = 3 };

// What every presentation of the style takes as it is presented.
typedef struct HaylenUiPresentationStyleTraits {
    HaylenStruct header;
    HaylenString effect;
    float duration;
    bool modeless;
    bool anchored;
} HaylenUiPresentationStyleTraits;

// The id of the type of `HaylenUiPresentationStyleTraits`, the hash of `haylen.ui.PresentationStyle.Traits`.
static const uint64_t HAYLEN_UI_PRESENTATION_STYLE_TRAITS_TYPE = 0xD75CC04C6A3FC136ULL;

// What the layout of a presentation depends on, with the options of the presentation.
typedef struct HaylenUiPresentationStyleFrame {
    HaylenStruct header;
    HaylenRect display;
    HaylenRect safe;
    float pointsPerUnit;
    float radius;
    float contentHeight;
    bool anchored;
    HaylenRect anchor;
    bool rightToLeft;
    bool compact;
    float offset;
    float top;
    float highest;
    float lowest;
    bool modal;
    float width;
    float maxWidth;
    float maxHeight;
    bool grabber;
} HaylenUiPresentationStyleFrame;

// The id of the type of `HaylenUiPresentationStyleFrame`, the hash of `haylen.ui.PresentationStyle.Frame`.
static const uint64_t HAYLEN_UI_PRESENTATION_STYLE_FRAME_TYPE = 0x6382354624473678ULL;

// Where a presentation lays out its screen and how it looks.
typedef struct HaylenUiPresentationStyleLayout {
    HaylenStruct header;
    HaylenRect area;
    HaylenRect surface;
    HaylenVec4 radii;
    HaylenRect grabber;
    bool arrow;
    HaylenVec2 arrowTip;
    bool arrowUp;
    float behindScale;
    bool backdrop;
    bool shadow;
    bool background;
    uint32_t drag;
} HaylenUiPresentationStyleLayout;

// The id of the type of `HaylenUiPresentationStyleLayout`, the hash of `haylen.ui.PresentationStyle.Layout`.
static const uint64_t HAYLEN_UI_PRESENTATION_STYLE_LAYOUT_TYPE = 0xC04533701D293139ULL;

// Where the messages of the style stack when they name no position, the middle, the start or the end of the top or bottom edge of the safe area.
enum HaylenUiMessageStylePosition { HAYLEN_UI_MESSAGE_STYLE_POSITION_TOP = 0, HAYLEN_UI_MESSAGE_STYLE_POSITION_TOP_START = 1, HAYLEN_UI_MESSAGE_STYLE_POSITION_TOP_END = 2, HAYLEN_UI_MESSAGE_STYLE_POSITION_BOTTOM = 3, HAYLEN_UI_MESSAGE_STYLE_POSITION_BOTTOM_START = 4, HAYLEN_UI_MESSAGE_STYLE_POSITION_BOTTOM_END = 5 };

// The corners that round the messages of the style.
enum HaylenUiMessageStyleCorners { HAYLEN_UI_MESSAGE_STYLE_CORNERS_PILL = 0, HAYLEN_UI_MESSAGE_STYLE_CORNERS_CONTROL = 1, HAYLEN_UI_MESSAGE_STYLE_CORNERS_PANEL = 2 };

// How far a message of the style travels as it comes in.
enum HaylenUiMessageStyleTravel { HAYLEN_UI_MESSAGE_STYLE_TRAVEL_MARGIN = 0, HAYLEN_UI_MESSAGE_STYLE_TRAVEL_HEIGHT = 1 };

// How the messages of the style behave.
typedef struct HaylenUiMessageStyleTraits {
    HaylenStruct header;
    uint32_t position;
    float duration;
    float actionDuration;
    uint32_t limit;
    bool replaces;
    bool fill;
    uint32_t corners;
    uint32_t travel;
} HaylenUiMessageStyleTraits;

// The id of the type of `HaylenUiMessageStyleTraits`, the hash of `haylen.ui.MessageStyle.Traits`.
static const uint64_t HAYLEN_UI_MESSAGE_STYLE_TRAITS_TYPE = 0xE88AC31DABDA5775ULL;

// What the UI knows of the frame.
typedef struct HaylenUiGuiAnchorFrame {
    HaylenStruct header;
    HaylenRect display;
    HaylenRect safe;
    uint64_t number;
    float seconds;
} HaylenUiGuiAnchorFrame;

// The id of the type of `HaylenUiGuiAnchorFrame`, the hash of `haylen.ui.GuiAnchor.Frame`.
static const uint64_t HAYLEN_UI_GUI_ANCHOR_FRAME_TYPE = 0xD0B39807F14E02F3ULL;

// A line with a dot at its end from the pivot of the GUI to a point, such as the part that a label above it names, which the UI draws under the GUI while the GUI shows by its point.
typedef struct HaylenUiGuiAnchorLeader {
    HaylenStruct header;
    HaylenVec2 point;
    HaylenColor color;
    float width;
} HaylenUiGuiAnchorLeader;

// The id of the type of `HaylenUiGuiAnchorLeader`, the hash of `haylen.ui.GuiAnchor.Leader`.
static const uint64_t HAYLEN_UI_GUI_ANCHOR_LEADER_TYPE = 0xFCDEFA41C6C50F27ULL;

// Where the GUI goes in the frame. Every field counts, so a GUI at its own size has a scale and an opacity of 1.
typedef struct HaylenUiGuiAnchorSpot {
    HaylenStruct header;
    bool visible;
    HaylenVec2 point;
    HaylenVec2 pivot;
    float scale;
    float opacity;
    float distance;
    bool clampToScreen;
    bool arrow;
    HaylenRect area;
    bool moving;
    HaylenUiGuiAnchorLeader leader;
} HaylenUiGuiAnchorSpot;

// The id of the type of `HaylenUiGuiAnchorSpot`, the hash of `haylen.ui.GuiAnchor.Spot`.
static const uint64_t HAYLEN_UI_GUI_ANCHOR_SPOT_TYPE = 0xDE28A83E679337B2ULL;

// The bits of the modifier keys held with a key.
enum HaylenUiLayerModifier { HAYLEN_UI_LAYER_MODIFIER_SHIFT = 0, HAYLEN_UI_LAYER_MODIFIER_CONTROL = 1, HAYLEN_UI_LAYER_MODIFIER_ALT = 2, HAYLEN_UI_LAYER_MODIFIER_SUPER = 3 };

// The actions that move through the UI and use what has the focus.
enum HaylenUiLayerNavigationAction { HAYLEN_UI_LAYER_NAVIGATION_ACTION_ACCEPT = 0, HAYLEN_UI_LAYER_NAVIGATION_ACTION_CANCEL = 1, HAYLEN_UI_LAYER_NAVIGATION_ACTION_LEFT = 2, HAYLEN_UI_LAYER_NAVIGATION_ACTION_RIGHT = 3, HAYLEN_UI_LAYER_NAVIGATION_ACTION_UP = 4, HAYLEN_UI_LAYER_NAVIGATION_ACTION_DOWN = 5, HAYLEN_UI_LAYER_NAVIGATION_ACTION_MENU = 6, HAYLEN_UI_LAYER_NAVIGATION_ACTION_FOCUS = 7, HAYLEN_UI_LAYER_NAVIGATION_ACTION_PAGE_PREVIOUS = 8, HAYLEN_UI_LAYER_NAVIGATION_ACTION_PAGE_NEXT = 9, HAYLEN_UI_LAYER_NAVIGATION_ACTION_FIRST = 10, HAYLEN_UI_LAYER_NAVIGATION_ACTION_LAST = 11 };

// An event of a pointer over the UI.
typedef struct HaylenUiLayerPointer {
    HaylenStruct header;
    uint32_t phase;
    uint64_t id;
    uint32_t device;
    HaylenVec2 position;
    HaylenVec2 scroll;
    bool hovering;
    HaylenPlatformEventQueuePen pen;
} HaylenUiLayerPointer;

// The id of the type of `HaylenUiLayerPointer`, the hash of `haylen.ui.Layer.Pointer`.
static const uint64_t HAYLEN_UI_LAYER_POINTER_TYPE = 0xBB9019F91B7D8E54ULL;

// A key that went down, repeated or came up.
typedef struct HaylenUiLayerKey {
    HaylenStruct header;
    HaylenString key;
    bool down;
    bool repeat;
    uint32_t modifiers;
    bool cancelled;
} HaylenUiLayerKey;

// The id of the type of `HaylenUiLayerKey`, the hash of `haylen.ui.Layer.Key`.
static const uint64_t HAYLEN_UI_LAYER_KEY_TYPE = 0xA5CAE541EA17AA1EULL;

// An action of the navigation of the UI that a key, a gamepad or a remote pressed or released.
typedef struct HaylenUiLayerAction {
    HaylenStruct header;
    uint32_t action;
    bool down;
    bool cancelled;
} HaylenUiLayerAction;

// The id of the type of `HaylenUiLayerAction`, the hash of `haylen.ui.Layer.Action`.
static const uint64_t HAYLEN_UI_LAYER_ACTION_TYPE = 0x46D6C1A26379A1DDULL;

// The property whose value the editor edits.
typedef struct HaylenUiPropertyEditorField {
    HaylenStruct header;
    HaylenString name;
    HaylenString type;
    bool readOnly;
    double min;
    double max;
    double step;
    HaylenString unit;
    const HaylenString* choices;
    size_t choicesCount;
} HaylenUiPropertyEditorField;

// The id of the type of `HaylenUiPropertyEditorField`, the hash of `haylen.ui.PropertyEditor.Field`.
static const uint64_t HAYLEN_UI_PROPERTY_EDITOR_FIELD_TYPE = 0xC907C8775B58B34CULL;

// A service that a provider may offer.
enum HaylenUiLanguageProviderService { HAYLEN_UI_LANGUAGE_PROVIDER_SERVICE_SUGGESTIONS = 0, HAYLEN_UI_LANGUAGE_PROVIDER_SERVICE_HOVER = 1, HAYLEN_UI_LANGUAGE_PROVIDER_SERVICE_SIGNATURE = 2, HAYLEN_UI_LANGUAGE_PROVIDER_SERVICE_ACTIONS = 3, HAYLEN_UI_LANGUAGE_PROVIDER_SERVICE_FORMATTING = 4, HAYLEN_UI_LANGUAGE_PROVIDER_SERVICE_DIAGNOSTICS = 5 };

// What a suggestion stands for, which sets the mark beside it in the list.
enum HaylenUiLanguageProviderSuggestionKind { HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_TEXT = 0, HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_KEYWORD = 1, HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_FUNCTION = 2, HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_METHOD = 3, HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_FIELD = 4, HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_VARIABLE = 5, HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_CONSTANT = 6, HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_MODULE = 7, HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_TYPE = 8, HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_KIND_SNIPPET = 9 };

// How much a diagnostic matters, which sets its color: an error, a warning or an information underlines its columns and marks its line, and a hint only shows its message.
enum HaylenUiLanguageProviderSeverity { HAYLEN_UI_LANGUAGE_PROVIDER_SEVERITY_ERROR = 0, HAYLEN_UI_LANGUAGE_PROVIDER_SEVERITY_WARNING = 1, HAYLEN_UI_LANGUAGE_PROVIDER_SEVERITY_INFORMATION = 2, HAYLEN_UI_LANGUAGE_PROVIDER_SEVERITY_HINT = 3 };

// What a provider offers, which the registry takes with it.
typedef struct HaylenUiLanguageProviderCapabilities {
    HaylenStruct header;
    const uint32_t* services;
    size_t servicesCount;
    HaylenString suggestionTriggers;
    HaylenString signatureTriggers;
    bool cancels;
} HaylenUiLanguageProviderCapabilities;

// The id of the type of `HaylenUiLanguageProviderCapabilities`, the hash of `haylen.ui.LanguageProvider.Capabilities`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_CAPABILITIES_TYPE = 0xB894E50389EAF2DFULL;

// A place in the text, its line and its column both counted from 1, the column in code points.
typedef struct HaylenUiLanguageProviderPosition {
    HaylenStruct header;
    uint32_t line;
    uint32_t column;
} HaylenUiLanguageProviderPosition;

// The id of the type of `HaylenUiLanguageProviderPosition`, the hash of `haylen.ui.LanguageProvider.Position`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_POSITION_TYPE = 0x0AA92474C8423E0AULL;

// What the editor asks about.
typedef struct HaylenUiLanguageProviderRequest {
    HaylenStruct header;
    uint64_t id;
    uint64_t revision;
    HaylenString document;
    HaylenString language;
    HaylenString text;
    HaylenUiLanguageProviderPosition position;
    HaylenUiLanguageProviderPosition end;
    uint32_t trigger;
} HaylenUiLanguageProviderRequest;

// The id of the type of `HaylenUiLanguageProviderRequest`, the hash of `haylen.ui.LanguageProvider.Request`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE = 0x311D5C3DEABA6C72ULL;

// A suggestion that completes the word at the caret.
typedef struct HaylenUiLanguageProviderSuggestion {
    HaylenStruct header;
    HaylenString label;
    uint32_t kind;
    HaylenString detail;
    HaylenString documentation;
    HaylenString insert;
} HaylenUiLanguageProviderSuggestion;

// The id of the type of `HaylenUiLanguageProviderSuggestion`, the hash of `haylen.ui.LanguageProvider.Suggestion`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTION_TYPE = 0x99EE5429FF6F4CADULL;

// An edit of the text of the request it answers, from one place to another.
typedef struct HaylenUiLanguageProviderEdit {
    HaylenStruct header;
    HaylenUiLanguageProviderPosition from;
    HaylenUiLanguageProviderPosition to;
    HaylenString text;
} HaylenUiLanguageProviderEdit;

// The id of the type of `HaylenUiLanguageProviderEdit`, the hash of `haylen.ui.LanguageProvider.Edit`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_EDIT_TYPE = 0xFA0DF20B3FF837B1ULL;

// A change that the provider offers for the selection, such as the fix of a diagnostic.
typedef struct HaylenUiLanguageProviderAction {
    HaylenStruct header;
    HaylenString title;
    const HaylenUiLanguageProviderEdit* edits;
    size_t editsCount;
} HaylenUiLanguageProviderAction;

// The id of the type of `HaylenUiLanguageProviderAction`, the hash of `haylen.ui.LanguageProvider.Action`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_ACTION_TYPE = 0x7CDC36853158DA9FULL;

// A diagnostic of a line over its columns, or of the whole line.
typedef struct HaylenUiLanguageProviderDiagnostic {
    HaylenStruct header;
    uint32_t line;
    uint32_t from;
    uint32_t to;
    uint32_t severity;
    HaylenString message;
} HaylenUiLanguageProviderDiagnostic;

// The id of the type of `HaylenUiLanguageProviderDiagnostic`, the hash of `haylen.ui.LanguageProvider.Diagnostic`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_DIAGNOSTIC_TYPE = 0x08638A32F92BED1EULL;

// The answer to `suggest`.
typedef struct HaylenUiLanguageProviderSuggestionsAnswer {
    HaylenStruct header;
    const HaylenUiLanguageProviderSuggestion* suggestions;
    size_t suggestionsCount;
} HaylenUiLanguageProviderSuggestionsAnswer;

// The id of the type of `HaylenUiLanguageProviderSuggestionsAnswer`, the hash of `haylen.ui.LanguageProvider.SuggestionsAnswer`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_SUGGESTIONS_ANSWER_TYPE = 0xF193FA03799005DCULL;

// The answer to `hover`.
typedef struct HaylenUiLanguageProviderHoverAnswer {
    HaylenStruct header;
    bool found;
    HaylenString text;
    HaylenUiLanguageProviderPosition from;
    HaylenUiLanguageProviderPosition to;
} HaylenUiLanguageProviderHoverAnswer;

// The id of the type of `HaylenUiLanguageProviderHoverAnswer`, the hash of `haylen.ui.LanguageProvider.HoverAnswer`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_HOVER_ANSWER_TYPE = 0xB6025EED5AF99E37ULL;

// The answer to `signature`.
typedef struct HaylenUiLanguageProviderSignatureAnswer {
    HaylenStruct header;
    bool found;
    HaylenString label;
    const HaylenString* parameters;
    size_t parametersCount;
    uint32_t active;
    HaylenString documentation;
} HaylenUiLanguageProviderSignatureAnswer;

// The id of the type of `HaylenUiLanguageProviderSignatureAnswer`, the hash of `haylen.ui.LanguageProvider.SignatureAnswer`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_SIGNATURE_ANSWER_TYPE = 0xBEFFADCD6E692297ULL;

// The answer to `findActions`.
typedef struct HaylenUiLanguageProviderActionsAnswer {
    HaylenStruct header;
    const HaylenUiLanguageProviderAction* actions;
    size_t actionsCount;
} HaylenUiLanguageProviderActionsAnswer;

// The id of the type of `HaylenUiLanguageProviderActionsAnswer`, the hash of `haylen.ui.LanguageProvider.ActionsAnswer`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_ACTIONS_ANSWER_TYPE = 0x06DF7F85943D8336ULL;

// The answer to `format`.
typedef struct HaylenUiLanguageProviderEditsAnswer {
    HaylenStruct header;
    const HaylenUiLanguageProviderEdit* edits;
    size_t editsCount;
} HaylenUiLanguageProviderEditsAnswer;

// The id of the type of `HaylenUiLanguageProviderEditsAnswer`, the hash of `haylen.ui.LanguageProvider.EditsAnswer`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_EDITS_ANSWER_TYPE = 0x4849D93BCAC9D520ULL;

// The answer to `diagnose`.
typedef struct HaylenUiLanguageProviderDiagnosticsAnswer {
    HaylenStruct header;
    const HaylenUiLanguageProviderDiagnostic* diagnostics;
    size_t diagnosticsCount;
} HaylenUiLanguageProviderDiagnosticsAnswer;

// The id of the type of `HaylenUiLanguageProviderDiagnosticsAnswer`, the hash of `haylen.ui.LanguageProvider.DiagnosticsAnswer`.
static const uint64_t HAYLEN_UI_LANGUAGE_PROVIDER_DIAGNOSTICS_ANSWER_TYPE = 0x101049F6CACF6C91ULL;

// How a GUI mounts.
typedef struct HaylenUiGuisMount {
    HaylenStruct header;
    uint32_t placement;
    int32_t layer;
    HaylenHandle surface;
    HaylenOwner owner;
} HaylenUiGuisMount;

// The id of the type of `HaylenUiGuisMount`, the hash of `haylen.ui.Guis.Mount`.
static const uint64_t HAYLEN_UI_GUIS_MOUNT_TYPE = 0x98498CD1C9103F5DULL;

// An event that a node of a GUI reported, valid while the listener runs.
typedef struct HaylenUiGuisEvent {
    HaylenStruct header;
    HaylenHandle gui;
    HaylenString node;
    HaylenString name;
    HaylenVariant value;
    HaylenString part;
    HaylenString item;
    bool hasIndex;
    uint32_t index;
    HaylenString cellType;
} HaylenUiGuisEvent;

// The id of the type of `HaylenUiGuisEvent`, the hash of `haylen.ui.Guis.Event`.
static const uint64_t HAYLEN_UI_GUIS_EVENT_TYPE = 0xFA33BB860E0B5A98ULL;

// The room that stays free along the edges of a surface, in units of the UI.
typedef struct HaylenUiSurfacesInsets {
    HaylenStruct header;
    float left;
    float top;
    float right;
    float bottom;
} HaylenUiSurfacesInsets;

// The id of the type of `HaylenUiSurfacesInsets`, the hash of `haylen.ui.Surfaces.Insets`.
static const uint64_t HAYLEN_UI_SURFACES_INSETS_TYPE = 0xB8817CE16A3E0AA6ULL;

// How a surface looks.
typedef struct HaylenUiSurfacesOptions {
    HaylenStruct header;
    uint32_t width;
    uint32_t height;
    float pixelDensity;
    HaylenUiSurfacesInsets safeInsets;
    HaylenColor clearColor;
    bool mipmaps;
    HaylenString name;
    bool decorative;
} HaylenUiSurfacesOptions;

// The id of the type of `HaylenUiSurfacesOptions`, the hash of `haylen.ui.Surfaces.Options`.
static const uint64_t HAYLEN_UI_SURFACES_OPTIONS_TYPE = 0x62A117B11972F302ULL;

// How the development tools and screen readers take the surface of an output, whose size, scale, safe area and clear color come from the output.
typedef struct HaylenUiSurfacesOutputOptions {
    HaylenStruct header;
    HaylenString name;
    bool decorative;
} HaylenUiSurfacesOutputOptions;

// The id of the type of `HaylenUiSurfacesOutputOptions`, the hash of `haylen.ui.Surfaces.OutputOptions`.
static const uint64_t HAYLEN_UI_SURFACES_OUTPUT_OPTIONS_TYPE = 0x2D5245AD113F0F29ULL;

// What a surface is now.
typedef struct HaylenUiSurfacesDescription {
    HaylenStruct header;
    HaylenVec2 size;
    float pixelDensity;
    HaylenRect safeArea;
    bool focused;
    bool visible;
} HaylenUiSurfacesDescription;

// The id of the type of `HaylenUiSurfacesDescription`, the hash of `haylen.ui.Surfaces.Description`.
static const uint64_t HAYLEN_UI_SURFACES_DESCRIPTION_TYPE = 0x50FE7C29308C8316ULL;

// How a change of theme reaches the screen.
typedef struct HaylenUiThemesChange {
    HaylenStruct header;
    float seconds;
} HaylenUiThemesChange;

// The id of the type of `HaylenUiThemesChange`, the hash of `haylen.ui.Themes.Change`.
static const uint64_t HAYLEN_UI_THEMES_CHANGE_TYPE = 0x8565ADC308768722ULL;

// How a split lays out its list and its detail.
enum HaylenUiNavigationSplitLayout { HAYLEN_UI_NAVIGATION_SPLIT_LAYOUT_EXPANDED = 0, HAYLEN_UI_NAVIGATION_SPLIT_LAYOUT_COLLAPSED = 1 };

// How a sheet shows on a wide screen.
enum HaylenUiNavigationSheetSize { HAYLEN_UI_NAVIGATION_SHEET_SIZE_FORM = 0, HAYLEN_UI_NAVIGATION_SHEET_SIZE_PAGE = 1 };

// What the height of a detent follows.
enum HaylenUiNavigationDetentKind { HAYLEN_UI_NAVIGATION_DETENT_KIND_MEDIUM = 0, HAYLEN_UI_NAVIGATION_DETENT_KIND_LARGE = 1, HAYLEN_UI_NAVIGATION_DETENT_KIND_FIT = 2, HAYLEN_UI_NAVIGATION_DETENT_KIND_HEIGHT = 3 };

// Whether a sheet shows its grabber.
enum HaylenUiNavigationGrabber { HAYLEN_UI_NAVIGATION_GRABBER_AUTO = 0, HAYLEN_UI_NAVIGATION_GRABBER_SHOWN = 1, HAYLEN_UI_NAVIGATION_GRABBER_HIDDEN = 2 };

// Whether a finger that drags from the edge where the interface starts takes the top screen of a stack back.
enum HaylenUiNavigationEdgeBack { HAYLEN_UI_NAVIGATION_EDGE_BACK_AUTO = 0, HAYLEN_UI_NAVIGATION_EDGE_BACK_ON = 1, HAYLEN_UI_NAVIGATION_EDGE_BACK_OFF = 2 };

// What happens to a message.
enum HaylenUiNavigationMessageEvent { HAYLEN_UI_NAVIGATION_MESSAGE_EVENT_APPEARED = 0, HAYLEN_UI_NAVIGATION_MESSAGE_EVENT_ACTION_PRESSED = 1, HAYLEN_UI_NAVIGATION_MESSAGE_EVENT_TAPPED = 2, HAYLEN_UI_NAVIGATION_MESSAGE_EVENT_DISMISSED = 3 };

// Why a message left.
enum HaylenUiNavigationMessageReason { HAYLEN_UI_NAVIGATION_MESSAGE_REASON_TIMEOUT = 0, HAYLEN_UI_NAVIGATION_MESSAGE_REASON_TAPPED = 1, HAYLEN_UI_NAVIGATION_MESSAGE_REASON_CLOSED = 2, HAYLEN_UI_NAVIGATION_MESSAGE_REASON_SWIPED = 3, HAYLEN_UI_NAVIGATION_MESSAGE_REASON_ACTION = 4, HAYLEN_UI_NAVIGATION_MESSAGE_REASON_DISMISSED = 5, HAYLEN_UI_NAVIGATION_MESSAGE_REASON_REPLACED = 6, HAYLEN_UI_NAVIGATION_MESSAGE_REASON_OWNER = 7 };

// How the screens of a change move.
typedef struct HaylenUiNavigationTransition {
    HaylenStruct header;
    HaylenString effect;
    float duration;
} HaylenUiNavigationTransition;

// The id of the type of `HaylenUiNavigationTransition`, the hash of `haylen.ui.Navigation.Transition`.
static const uint64_t HAYLEN_UI_NAVIGATION_TRANSITION_TYPE = 0x8D4D3EE874EF3255ULL;

// How a stack shows its screens.
typedef struct HaylenUiNavigationStack {
    HaylenStruct header;
    HaylenHandle gui;
    HaylenString node;
    HaylenObject root;
    uint32_t edgeBack;
    HaylenOwner owner;
} HaylenUiNavigationStack;

// The id of the type of `HaylenUiNavigationStack`, the hash of `haylen.ui.Navigation.Stack`.
static const uint64_t HAYLEN_UI_NAVIGATION_STACK_TYPE = 0x7EC8A8AF89DE467EULL;

// A tab and the root screen of its stack.
typedef struct HaylenUiNavigationTab {
    HaylenStruct header;
    HaylenString id;
    HaylenObject root;
} HaylenUiNavigationTab;

// The id of the type of `HaylenUiNavigationTab`, the hash of `haylen.ui.Navigation.Tab`.
static const uint64_t HAYLEN_UI_NAVIGATION_TAB_TYPE = 0xC503EDB7AAF46E0DULL;

// How tabs show their stacks.
typedef struct HaylenUiNavigationTabs {
    HaylenStruct header;
    HaylenHandle gui;
    HaylenString node;
    const HaylenUiNavigationTab* tabs;
    size_t tabsCount;
    HaylenString selected;
    HaylenOwner owner;
} HaylenUiNavigationTabs;

// The id of the type of `HaylenUiNavigationTabs`, the hash of `haylen.ui.Navigation.Tabs`.
static const uint64_t HAYLEN_UI_NAVIGATION_TABS_TYPE = 0xBA1B6D177D57C01AULL;

// How a split shows a list and its detail.
typedef struct HaylenUiNavigationSplit {
    HaylenStruct header;
    HaylenHandle primaryGui;
    HaylenString primaryNode;
    HaylenHandle detailGui;
    HaylenString detailNode;
    HaylenObject root;
    HaylenObject placeholder;
    uint32_t layout;
    HaylenOwner owner;
} HaylenUiNavigationSplit;

// The id of the type of `HaylenUiNavigationSplit`, the hash of `haylen.ui.Navigation.Split`.
static const uint64_t HAYLEN_UI_NAVIGATION_SPLIT_TYPE = 0x81245AD37144E8A6ULL;

// A height a sheet rests at.
typedef struct HaylenUiNavigationDetent {
    HaylenStruct header;
    uint32_t kind;
    float height;
} HaylenUiNavigationDetent;

// The id of the type of `HaylenUiNavigationDetent`, the hash of `haylen.ui.Navigation.Detent`.
static const uint64_t HAYLEN_UI_NAVIGATION_DETENT_TYPE = 0xB58373BB8026066CULL;

// How a presentation shows its screen.
typedef struct HaylenUiNavigationPresentationOptions {
    HaylenStruct header;
    HaylenString style;
    HaylenUiNavigationTransition transition;
    bool dismissible;
    bool modal;
    bool contentDrags;
    HaylenColor color;
    float blur;
    float opacity;
    float maxWidth;
    float maxHeight;
    uint32_t size;
    const HaylenUiNavigationDetent* detents;
    size_t detentsCount;
    uint32_t detent;
    uint32_t grabber;
    float width;
    HaylenHandle anchorGui;
    HaylenString anchorNode;
} HaylenUiNavigationPresentationOptions;

// The id of the type of `HaylenUiNavigationPresentationOptions`, the hash of `haylen.ui.Navigation.PresentationOptions`.
static const uint64_t HAYLEN_UI_NAVIGATION_PRESENTATION_OPTIONS_TYPE = 0x0187A1FA658208C4ULL;

// A screen to present over every GUI.
typedef struct HaylenUiNavigationPresentation {
    HaylenStruct header;
    HaylenObject screen;
    HaylenUiNavigationPresentationOptions options;
    HaylenOwner owner;
} HaylenUiNavigationPresentation;

// The id of the type of `HaylenUiNavigationPresentation`, the hash of `haylen.ui.Navigation.Presentation`.
static const uint64_t HAYLEN_UI_NAVIGATION_PRESENTATION_TYPE = 0x73AB1C2FE60CCAAAULL;

// What happened to a message.
typedef struct HaylenUiNavigationMessageReport {
    HaylenStruct header;
    HaylenHandle message;
    uint32_t event;
    uint32_t reason;
} HaylenUiNavigationMessageReport;

// The id of the type of `HaylenUiNavigationMessageReport`, the hash of `haylen.ui.Navigation.MessageReport`.
static const uint64_t HAYLEN_UI_NAVIGATION_MESSAGE_REPORT_TYPE = 0xAE33C35B677384A3ULL;

// A screen of a stack, a tab, a split or a presentation shows and its transition ended, whoever made it. It arrives right before the screen hears `appeared`.
typedef struct HaylenUiNavigationScreenAppeared {
    HaylenStruct header;
    HaylenString name;
    HaylenString location;
} HaylenUiNavigationScreenAppeared;

// The id of the type of `HaylenUiNavigationScreenAppeared`, the hash of `haylen.ui.Navigation.ScreenAppeared`.
static const uint64_t HAYLEN_UI_NAVIGATION_SCREEN_APPEARED_TYPE = 0x3EA3776E90223EDEULL;

// The name of the type of `HaylenUiNavigationScreenAppeared` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_UI_NAVIGATION_SCREEN_APPEARED_NAME[] = "ScreenAppeared";

// A screen no longer shows, as another one covers it, its tab hides or it left. It arrives right before the screen hears `disappeared`.
typedef struct HaylenUiNavigationScreenDisappeared {
    HaylenStruct header;
    HaylenString name;
    HaylenString location;
} HaylenUiNavigationScreenDisappeared;

// The id of the type of `HaylenUiNavigationScreenDisappeared`, the hash of `haylen.ui.Navigation.ScreenDisappeared`.
static const uint64_t HAYLEN_UI_NAVIGATION_SCREEN_DISAPPEARED_TYPE = 0xC22CF1DE684FF65AULL;

// The name of the type of `HaylenUiNavigationScreenDisappeared` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_UI_NAVIGATION_SCREEN_DISAPPEARED_NAME[] = "ScreenDisappeared";

// What the text of a parameter reads as.
enum HaylenUiRoutersParameterType { HAYLEN_UI_ROUTERS_PARAMETER_TYPE_STRING = 0, HAYLEN_UI_ROUTERS_PARAMETER_TYPE_INTEGER = 1, HAYLEN_UI_ROUTERS_PARAMETER_TYPE_NUMBER = 2, HAYLEN_UI_ROUTERS_PARAMETER_TYPE_BOOLEAN = 3 };

// A parameter of the query of a link, which a link may leave out.
typedef struct HaylenUiRoutersParameter {
    HaylenStruct header;
    HaylenString name;
    uint32_t type;
} HaylenUiRoutersParameter;

// The id of the type of `HaylenUiRoutersParameter`, the hash of `haylen.ui.Routers.Parameter`.
static const uint64_t HAYLEN_UI_ROUTERS_PARAMETER_TYPE = 0x9B352480A5CAF8D9ULL;

// A route.
typedef struct HaylenUiRoutersRoute {
    HaylenStruct header;
    HaylenString name;
    HaylenString path;
    const HaylenUiRoutersParameter* query;
    size_t queryCount;
    HaylenString tab;
    HaylenString parent;
    bool detail;
    bool selectsTab;
    bool presented;
    HaylenUiNavigationPresentationOptions present;
} HaylenUiRoutersRoute;

// The id of the type of `HaylenUiRoutersRoute`, the hash of `haylen.ui.Routers.Route`.
static const uint64_t HAYLEN_UI_ROUTERS_ROUTE_TYPE = 0xF14761AC49EDED77ULL;

// What a router is made of.
typedef struct HaylenUiRoutersOptions {
    HaylenStruct header;
    HaylenHandle tabs;
    HaylenHandle stack;
    const HaylenUiRoutersRoute* routes;
    size_t routesCount;
    const HaylenString* schemes;
    size_t schemesCount;
    const HaylenString* hosts;
    size_t hostsCount;
    bool links;
    bool restore;
} HaylenUiRoutersOptions;

// The id of the type of `HaylenUiRoutersOptions`, the hash of `haylen.ui.Routers.Options`.
static const uint64_t HAYLEN_UI_ROUTERS_OPTIONS_TYPE = 0xB4C5CA700291B930ULL;

// What a link matches, which stays valid until the next call.
typedef struct HaylenUiRoutersMatch {
    HaylenStruct header;
    bool matched;
    HaylenString route;
    HaylenVariant parameters;
} HaylenUiRoutersMatch;

// The id of the type of `HaylenUiRoutersMatch`, the hash of `haylen.ui.Routers.Match`.
static const uint64_t HAYLEN_UI_ROUTERS_MATCH_TYPE = 0xFD8C21A6246291F7ULL;

// A kind of node that trees name now.
typedef struct HaylenUiComponentKindsKindEntry {
    HaylenStruct header;
    HaylenString name;
    uint32_t type;
    bool builtIn;
} HaylenUiComponentKindsKindEntry;

// The id of the type of `HaylenUiComponentKindsKindEntry`, the hash of `haylen.ui.ComponentKinds.KindEntry`.
static const uint64_t HAYLEN_UI_COMPONENT_KINDS_KIND_ENTRY_TYPE = 0x20585586E4262EB8ULL;

// What the nodes of a kind are: the type of their properties, the children they hold, the parts, style properties and variants that styles name, whether the focus reaches them and what makes them a control.
typedef struct HaylenUiComponentKindsDescription {
    HaylenStruct header;
    uint32_t type;
    uint32_t childLimit;
    const HaylenString* parts;
    size_t partsCount;
    HaylenVariant styleProperties;
    HaylenVariant styles;
    bool focusable;
    bool replaces;
    HaylenObject control;
    const HaylenString* events;
    size_t eventsCount;
    const HaylenString* playerProperties;
    size_t playerPropertiesCount;
} HaylenUiComponentKindsDescription;

// The id of the type of `HaylenUiComponentKindsDescription`, the hash of `haylen.ui.ComponentKinds.Description`.
static const uint64_t HAYLEN_UI_COMPONENT_KINDS_DESCRIPTION_TYPE = 0xF079A1390B5E2AD4ULL;

// The node that shows a file.
typedef struct HaylenUiFilePreviewsView {
    HaylenStruct header;
    HaylenString kind;
    HaylenString property;
} HaylenUiFilePreviewsView;

// The id of the type of `HaylenUiFilePreviewsView`, the hash of `haylen.ui.FilePreviews.View`.
static const uint64_t HAYLEN_UI_FILE_PREVIEWS_VIEW_TYPE = 0x6F0C50062E96BEB4ULL;

// What an editor edits, by either its type or its name.
typedef struct HaylenUiPropertyEditorsMatch {
    HaylenStruct header;
    HaylenString type;
    HaylenString property;
} HaylenUiPropertyEditorsMatch;

// The id of the type of `HaylenUiPropertyEditorsMatch`, the hash of `haylen.ui.PropertyEditors.Match`.
static const uint64_t HAYLEN_UI_PROPERTY_EDITORS_MATCH_TYPE = 0xD7335F28AD0FB34CULL;

// What a kind of node or a layer of a plugin draws with, in units of the UI, which the UI hands it for the duration of the call that paints. The UI records what it draws and replays it in the place of the node or the layer, inside the clips of the areas that scroll around it.
typedef struct HaylenUiPainterTable {
    // Fills a rectangle whose corners round by a radius.
    void (*fillRect)(void* self, HaylenRect bounds, float radius, HaylenColor color);
    // Draws the outline of a rectangle whose corners round by a radius, inside its edge.
    void (*strokeRect)(void* self, HaylenRect bounds, float radius, float width, HaylenColor color);
    // Fills a circle.
    void (*fillCircle)(void* self, HaylenVec2 center, float radius, HaylenColor color);
    // Draws a straight line.
    void (*drawLine)(void* self, HaylenVec2 from, HaylenVec2 to, float width, HaylenColor color);
    // Draws a line of text in the body font of the theme, from the left of the bounds and centered between their top and bottom, cut with an ellipsis where it is wider than them.
    HaylenResult (*drawText)(void* self, HaylenRect bounds, HaylenString text, HaylenColor color, HaylenError* error);
    // Draws an image of the package of the app stretched over a rectangle, which the UI loads in the background and draws once it arrived.
    HaylenResult (*drawImage)(void* self, HaylenString path, HaylenRect bounds, HaylenColor tint, HaylenError* error);
    // Clips what the painter draws after the call to a rectangle whose corners round by a radius, inside the clip before it, until `popClip`.
    void (*pushClip)(void* self, HaylenRect bounds, float radius);
    // Ends the clip that the last `pushClip` began.
    HaylenResult (*popClip)(void* self, HaylenError* error);
    // Draws the box of the node or of a part of its kind as the style of the node resolves it in its states: its background, border, corners and shadows. Only the painter of a kind of node has a style, so the painter of a layer fails.
    HaylenResult (*drawBox)(void* self, HaylenString part, HaylenRect bounds, HaylenError* error);
    // Returns the text color of the node or of a part of its kind, as the style of the node resolves it in its states, or the text color of the theme when the style sets none. Only the painter of a kind of node has a style, so the painter of a layer fails.
    HaylenResult (*getTextColor)(void* self, HaylenString part, HaylenColor* result, HaylenError* error);
    // Returns the value of a style property of the kind that holds a color, for the node or one of its parts, as the style of the node resolves it in its states. A change of the value paints the node again. Only the painter of a kind of node has a style, so the painter of a layer fails, as does a property that the kind does not declare or that holds a number.
    HaylenResult (*getStyleColor)(void* self, HaylenString part, HaylenString property, HaylenColor* result, HaylenError* error);
    // Returns the value of a style property of the kind that holds a number, for the node or one of its parts, as the style of the node resolves it in its states. A change of the value paints the node again. Only the painter of a kind of node has a style, so the painter of a layer fails, as does a property that the kind does not declare or that holds a color.
    HaylenResult (*getStyleNumber)(void* self, HaylenString part, HaylenString property, float* result, HaylenError* error);
    // Draws a text in a font of the theme from the top of the bounds, in lines that wrap at their width, as `paint` of a kind of a script draws one.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The painter draws text only as one line in the body font."
    HaylenResult (*drawParagraph)(void* self, HaylenRect bounds, HaylenString text, uint32_t font, HaylenColor color, uint32_t align, HaylenError* error);
    // Returns a font of the theme, such as to write the texts of a draw list in the font of the UI. A change of the font paints the node again.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The painter tells no font of the theme."
    HaylenResult (*getFont)(void* self, uint32_t font, HaylenUiPainterFont* result, HaylenError* error);
    // Draws a list of `haylen.graphics2d.DrawLists2D` with its origin at a point, with its shapes, glass, polygons, lines, paths, texts, images and meshes, inside the clips of the painter. The node keeps the list and shows it as it is in every frame, so a plugin that records the list again changes what the node shows without a new paint. Fails with `invalid` for a list that left a clip, a fade or a filter open.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The painter draws no draw list."
    HaylenResult (*drawList)(void* self, HaylenHandle list, HaylenVec2 origin, HaylenError* error);
} HaylenUiPainterTable;

// A kind of node that a plugin adds to the UI, such as a gauge, a waveform or a container that lays its children out in a way of its own, whose nodes lay out and paint with the nodes of the built-in kinds. Each node holds an object of the registered type of the kind, which the kind makes and destroys, and whose properties the trees of the GUIs set through the accessors of the type. The object of the kind stays usable until it destroyed the last node it made.
typedef struct HaylenUiComponentKindTable {
    // Makes the object of a new node.
    HaylenResult (*create)(void* self, const HaylenUiComponentKindNode* options, HaylenInstance* result, HaylenError* error);
    // Destroys the object of a node that left its GUI.
    // The pointer may be null. A call then does nothing.
    void (*destroy)(void* self, HaylenInstance node);
    // Returns the size that the content of the node takes within the room that the layout offers, measuring the children that it lays out through `children`.
    // The pointer may be null. The node takes only the room that its properties and its parent give it.
    HaylenResult (*measure)(void* self, HaylenInstance node, HaylenVec2 available, HaylenObject children, HaylenVec2* result, HaylenError* error);
    // Hears where the content of the node lies once the layout placed it, and places each of its children inside it through `children`. A child that the kind does not place lies over the whole content.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*arrange)(void* self, HaylenInstance node, HaylenRect bounds, HaylenObject children, HaylenError* error);
    // Paints the content of the node under its children, which the UI records again only after a property of the node changed, its states changed or its layout moved it.
    HaylenResult (*paint)(void* self, HaylenInstance node, HaylenObject painter, HaylenRect bounds, HaylenError* error);
} HaylenUiComponentKindTable;

// The children of a node of a kind of a plugin, which the UI hands the kind while it measures and arranges the node, in the order of the tree.
typedef struct HaylenUiComponentChildrenTable {
    // Returns how many children the node has.
    uint32_t (*getCount)(void* self);
    // Measures a child within a room, which lays out its own children.
    HaylenResult (*measure)(void* self, uint32_t index, HaylenVec2 available, HaylenVec2* result, HaylenError* error);
    // Places a child once the node knows where its content lies, which arranges the children of the child.
    HaylenResult (*place)(void* self, uint32_t index, HaylenRect bounds, HaylenError* error);
} HaylenUiComponentChildrenTable;

// What makes the nodes of a kind of a plugin a control: the pointers, keys and navigation actions that reach them, the states that pick the styles of their parts and what screen readers read of them. The focus reaches a node of a kind whose description makes it focusable, the screen readers act on it through the focus as a keyboard does, and a press, a hover and the focus set their states by themselves.
typedef struct HaylenUiComponentControlTable {
    // Hears a pointer that the node won, from its press to its release, and the mouse or a pen that enters and leaves it. A node of a control wins the tap of a pointer that goes down on it, while an area that scrolls around it takes a pointer that travels past the slop.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*handlePointer)(void* self, HaylenInstance node, const HaylenUiLayerPointer* event, HaylenError* error);
    // Hears a key while the focus is on the node or on a node inside it, which goes on to the node around it unless the node takes it.
    // The pointer may be null. The key goes on to the node around it.
    HaylenResult (*handleKey)(void* self, HaylenInstance node, const HaylenUiLayerKey* event, bool* result, HaylenError* error);
    // Hears a navigation action while the focus is on the node or on a node inside it, such as `accept` from a key, a gamepad, a remote or a screen reader that activates the node.
    // The pointer may be null. The action goes on to the node around it, and a direction moves the focus.
    HaylenResult (*handleAction)(void* self, HaylenInstance node, const HaylenUiLayerAction* event, bool* result, HaylenError* error);
    // Returns the states of the node that the kind decides, such as `checked` or `loading`, which the UI reads as it draws the node and which pick the styles of its parts with the states that the UI sets.
    // The pointer may be null. The node shows only the states that the UI sets, such as `hovered` and `focused`.
    HaylenResult (*getStates)(void* self, HaylenInstance node, uint32_t* result, HaylenError* error);
    // Describes the node to screen readers with one element, whose role, label, value, hint, states and actions the node takes, while the UI gives it its id, its parent and its bounds.
    // The pointer may be null. Screen readers find no element for the node, and its children join the element around it.
    HaylenResult (*describe)(void* self, HaylenInstance node, HaylenObject elements, bool* result, HaylenError* error);
} HaylenUiComponentControlTable;

// A screen of a plugin that the navigation shows in a stack, a tab, a split or a presentation. The navigation builds its GUI from the tree that the screen returns the first time it shows, keeps that GUI while the screen lives and tells the screen each step of its life, after which `remove` ends it and the navigation calls it no more.
typedef struct HaylenUiScreenTable {
    // Returns the tree of nodes of the GUI of the screen, which the navigation builds the first time the screen shows. The tree is a map with the `kind` of its root, its properties and its `children`, as the GUI files of the UI hold it.
    HaylenResult (*build)(void* self, HaylenVariant* result, HaylenError* error);
    // The screen starts to show, as it comes on top of its stack, its presentation opens or its tab shows again.
    // The pointer may be null. A call then does nothing.
    void (*appear)(void* self);
    // The transition that showed the screen ended, and input reaches it.
    // The pointer may be null. A call then does nothing.
    void (*appeared)(void* self);
    // The screen starts to leave the screen.
    // The pointer may be null. A call then does nothing.
    void (*disappear)(void* self);
    // The screen no longer shows.
    // The pointer may be null. A call then does nothing.
    void (*disappeared)(void* self);
    // Runs every frame in which the screen draws, on real time.
    // The pointer may be null. A call then does nothing.
    void (*update)(void* self, float deltaSeconds);
    // Hears that the system back is about to take the screen away, such as to ask first whether to drop a draft.
    // The pointer may be null. The system back takes the screen away at once.
    bool (*back)(void* self);
    // The screen left its stack or its presentation for good, and its GUI unmounts right after.
    // The pointer may be null. A call then does nothing.
    void (*remove)(void* self);
    // Returns the name of the screen that `ScreenAppeared` and `ScreenDisappeared` tell, such as `checkout`, which the navigation asks once as it takes the screen.
    // The pointer may be null. The screen has no name.
    HaylenString (*getName)(void* self);
} HaylenUiScreenTable;

// What makes the screens of the routes of a router of `haylen.ui.Routers`.
typedef struct HaylenUiRouteScreensTable {
    // Returns the screen of a route, which the navigation shows and ends with its `remove` as every screen.
    HaylenResult (*makeScreen)(void* self, HaylenString route, HaylenVariant parameters, HaylenObject* result, HaylenError* error);
    // Hears of a link that opened the app and that no route matches, which the engine logs as an error too.
    void (*unmatched)(void* self, HaylenString link);
} HaylenUiRouteScreensTable;

// How a screen of the navigation looks at a point of its transition, which `haylen.ui.NavigationEffects` keeps by name, such as an effect that flips the screens like cards. The navigation asks it in every frame of a transition for each screen that comes or goes, and draws the screen, with the surface of its presentation, moved by the offset of the pose and scaled around its center, faded and tinted by the rest of it.
typedef struct HaylenUiNavigationEffectTable {
    // Returns how the screen draws at a point of its transition.
    HaylenResult (*pose)(void* self, const HaylenUiNavigationEffectFrame* frame, HaylenUiNavigationEffectPose* result, HaylenError* error);
} HaylenUiNavigationEffectTable;

// How the presentations of a style lay out, look and move, which `haylen.ui.PresentationStyles` keeps by name, such as a panel that slides in from the end edge. The navigation reads the traits of the style once as it presents a screen, and in every frame that the presentation draws asks whether the style becomes another one on that frame, then asks the layout of the style it shows as.
typedef struct HaylenUiPresentationStyleTable {
    // Returns the traits of the style.
    HaylenResult (*describe)(void* self, HaylenUiPresentationStyleTraits* result, HaylenError* error);
    // Returns the name of the style that a presentation takes on a frame instead of this one, such as `sheet` on a compact screen, or an empty name to keep this style. The navigation follows one change of style.
    // The pointer may be null. The presentation keeps this style on every frame.
    HaylenResult (*adapt)(void* self, const HaylenUiPresentationStyleFrame* frame, HaylenString* result, HaylenError* error);
    // Returns where a presentation lays out its screen and how it looks on a frame.
    HaylenResult (*layout)(void* self, const HaylenUiPresentationStyleFrame* frame, HaylenUiPresentationStyleLayout* result, HaylenError* error);
} HaylenUiPresentationStyleTable;

// How the messages of a style behave, which `haylen.ui.MessageStyles` keeps by name, such as a bubble of a chat. The theme paints every style. The service reads the traits of the style once as it adds it, and a message keeps them from the moment it is shown.
typedef struct HaylenUiMessageStyleTable {
    // Returns the traits of the style.
    HaylenResult (*describe)(void* self, HaylenUiMessageStyleTraits* result, HaylenError* error);
} HaylenUiMessageStyleTable;

// Places a GUI on the screen in every frame from something the UI knows nothing of, such as a point of a world that a camera sees or a place on a map. The function `setAnchor` of `haylen.ui.Guis` gives one to a GUI.
typedef struct HaylenUiGuiAnchorTable {
    // Returns where the GUI goes. The UI asks once or more in each frame it draws, always with the same number within one frame.
    HaylenResult (*locate)(void* self, const HaylenUiGuiAnchorFrame* frame, HaylenUiGuiAnchorSpot* result, HaylenError* error);
    // Lets go of the anchor, which places the GUI no more.
    void (*release)(void* self);
} HaylenUiGuiAnchorTable;

// A layer of a plugin in the layer stack of the UI, which draws above or below the GUIs of the app by its order and hears the input that the layers above it leave, such as the GUI of a tool that a plugin draws itself. The first layer that takes an event ends its way down, and a layer that takes a press keeps every later event of that pointer, key or action until it is released.
typedef struct HaylenUiLayerTable {
    // Returns whether what the layer drew in the last frame covers a point, which is what the person saw.
    // The pointer may be null. The layer covers no point, so the pointer reaches the layers below it.
    bool (*hitTest)(void* self, HaylenVec2 point);
    // Hears an event of a pointer and returns whether the layer takes it. A layer that lets a press pass sends it on to the layers below.
    // The pointer may be null. The event goes on to the layers below.
    HaylenResult (*handlePointer)(void* self, const HaylenUiLayerPointer* event, bool* result, HaylenError* error);
    // Hears a key and returns whether the layer takes it.
    // The pointer may be null. The key goes on to the layers below.
    HaylenResult (*handleKey)(void* self, const HaylenUiLayerKey* event, bool* result, HaylenError* error);
    // Hears an action of the navigation and returns whether the layer takes it.
    // The pointer may be null. The action goes on to the layers below.
    HaylenResult (*handleAction)(void* self, const HaylenUiLayerAction* event, bool* result, HaylenError* error);
    // Draws the layer in its turn, after the layers under it.
    HaylenResult (*draw)(void* self, HaylenObject painter, HaylenError* error);
    // Returns whether what the layer shows still moves, so an app that redraws on change keeps drawing frames.
    // The pointer may be null. An app that redraws on change draws the layer again only when something else asks for a frame.
    bool (*isAnimating)(void* self);
} HaylenUiLayerTable;

// Where an accessibility provider adds the elements that screen readers read for what it draws, which the UI hands it for the duration of the call.
typedef struct HaylenUiAccessibilityElementsTable {
    // Adds an element, whose id the provider gives and keeps from frame to frame, so the platform follows it.
    HaylenResult (*add)(void* self, const HaylenPlatformAccessibilityElement* element, HaylenError* error);
} HaylenUiAccessibilityElementsTable;

// What screen readers read for something that a plugin draws without nodes of the UI, such as a layer of its own or a game in a play area, and how it answers their actions.
typedef struct HaylenUiAccessibilityProviderTable {
    // Adds the elements of this frame, which the UI asks for only while the platform or the app wants the tree and compares with those of the last frame, so the platform hears only what changed.
    HaylenResult (*describe)(void* self, HaylenObject elements, HaylenError* error);
    // Performs an action that a screen reader asked of an element of the provider, and returns whether it did.
    HaylenResult (*perform)(void* self, uint64_t element, uint32_t action, bool* result, HaylenError* error);
} HaylenUiAccessibilityProviderTable;

// An editor that tools, such as the `inspector`, show a value with in the row of its property. The tool builds the cell that the editor was added with, puts the fields that `show` returns into the nodes that bind them, and hands `read` each field that the person changes.
typedef struct HaylenUiPropertyEditorTable {
    // Tells whether the editor shows a value, so one that cannot show a form of the value leaves it to the editor that was added before it.
    HaylenResult (*accepts)(void* self, const HaylenUiPropertyEditorField* field, HaylenVariant value, bool* result, HaylenError* error);
    // Returns the fields that the nodes of the cell bind for a value, a map by their names, such as `{"percent": 40}`.
    HaylenResult (*show)(void* self, const HaylenUiPropertyEditorField* field, HaylenVariant value, HaylenVariant* result, HaylenError* error);
    // Returns the value that a change of one field makes of the current one. A change that makes no value, such as text that is no number, fails with `invalid`, and the property keeps its value.
    HaylenResult (*read)(void* self, const HaylenUiPropertyEditorField* field, HaylenVariant current, HaylenString changed, HaylenVariant value, HaylenVariant* result, HaylenError* error);
} HaylenUiPropertyEditorTable;

// A field of text that a plugin draws itself, such as a field of a layer of its own, which edits through the text input of the platform with its input methods and its on-screen keyboard while its session lasts.
typedef struct HaylenUiTextInputSessionTable {
    // Hears the text and the selection of the field after the person typed, composed, pasted, took an edit back or moved the caret.
    HaylenResult (*edit)(void* self, HaylenString text, int32_t selectionStart, int32_t selectionEnd, HaylenError* error);
    // Hears what the person asked for with a key, a gesture or a menu of the system besides an edit: the return key of a field of one line as `submit`, Tab as `next` and with Shift as `previous`, a choice of the list at the caret of a field that tells `choosing`, a move between the rows of a field that tells `rowMoves`, and `undo` and `redo` for a plugin that keeps the history of its field, which it tells with `canUndo` or `canRedo`. An action that the plugin does not know or does not want leaves the text and the editing as they are.
    HaylenResult (*act)(void* self, uint32_t action, HaylenError* error);
    // Hears that the editing ended without the plugin, the one call that ends it, such as when the person pressed escape, closed the on-screen keyboard or another field took the text input, after which the session no longer hears the field.
    HaylenResult (*end)(void* self, HaylenError* error);
} HaylenUiTextInputSessionTable;

// A source of the language services of the code editors of a language, such as a client of the Language Server Protocol that a plugin brings: the suggestions that complete the word at the caret, the hint of a word, the signature of a call, the code actions of a selection, the edits that format the text and the diagnostics of the text. The editor asks it only for the services that its capabilities name, each request with an id, the revision of the text and the whole text, and the provider answers each request once through its callback on the frame thread, in the call or in a later frame. The editor cancels a request that a newer one or an edit left behind and drops its answer.
typedef struct HaylenUiLanguageProviderTable {
    // Answers with the suggestions that complete the word at the caret. The provider calls the callback once on the frame thread, in the call or in a later frame.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The language gives no suggestions."
    HaylenResult (*suggest)(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error);
    // Answers with the hint of the place. The provider calls the callback once on the frame thread, in the call or in a later frame.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The language gives no hints."
    HaylenResult (*hover)(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error);
    // Answers with the signature of the call around the caret. The provider calls the callback once on the frame thread, in the call or in a later frame.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The language gives no signatures."
    HaylenResult (*signature)(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error);
    // Answers with the code actions of the selection. The provider calls the callback once on the frame thread, in the call or in a later frame.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The language gives no code actions."
    HaylenResult (*findActions)(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error);
    // Answers with the edits that format the text. The provider calls the callback once on the frame thread, in the call or in a later frame.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The language formats no text."
    HaylenResult (*format)(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error);
    // Answers with the diagnostics of the text. The provider calls the callback once on the frame thread, in the call or in a later frame.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The language gives no diagnostics."
    HaylenResult (*diagnose)(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error);
    // Hears that the editor no longer wants the answer to a request, so the provider may stop its work, which the editor calls only for a provider whose capabilities say that it cancels.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*cancel)(void* self, uint64_t id, HaylenError* error);
} HaylenUiLanguageProviderTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiGuisTable`.
static const char HAYLEN_UI_GUIS_SERVICE[] = "haylen.ui.Guis";

// The GUIs of the app, each a tree of nodes that the UI lays out, draws and hands the input of the player.
typedef struct HaylenUiGuisTable {
    // Builds a GUI from a tree of nodes and mounts it. The tree is a map with the `kind` of its root, its properties and its `children`, as the GUI files of the UI hold it.
    HaylenResult (*mount)(void* self, HaylenVariant tree, const HaylenUiGuisMount* options, HaylenHandle* result, HaylenError* error);
    // Unmounts a GUI, whose handle then goes stale. A GUI whose collections bind cells refuses to unmount.
    HaylenResult (*unmount)(void* self, HaylenHandle gui, HaylenError* error);
    // Sets properties of a node of a GUI by the id of the node, which the GUI applies before it next lays out.
    HaylenResult (*set)(void* self, HaylenHandle gui, HaylenString node, HaylenVariant properties, HaylenError* error);
    // Returns the current value of a property of a node, with what the person changed, such as the text of a field.
    HaylenResult (*get)(void* self, HaylenHandle gui, HaylenString node, HaylenString property, HaylenVariant* result, HaylenError* error);
    // Replaces the children of a node with those of a list, which adds the nodes that the list holds more and removes the ones that it leaves out. A new node with the id of one that it replaces keeps its focus, the text being edited and the place of its scroll, and the listeners of that id hear it. Every node is checked before anything changes. Fails with `failed` while the GUI draws or its collections bind cells.
    HaylenResult (*replaceChildren)(void* self, HaylenHandle gui, HaylenString node, HaylenVariant children, HaylenError* error);
    // Sends a node a command, such as `focus`, which moves the focus of the keyboard, the gamepads and the remotes to it, `open` of a `contextMenu` or `scrollTo` of a `scroll`. Fails with `invalid` for a command that the kind of the node does not answer.
    HaylenResult (*command)(void* self, HaylenHandle gui, HaylenString node, HaylenString name, HaylenVariant arguments, HaylenError* error);
    // Shows a GUI that `hide` hid, whose focus comes back unless it moved elsewhere. The property `visible` shows and hides one node.
    HaylenResult (*show)(void* self, HaylenHandle gui, HaylenError* error);
    // Hides a GUI, which keeps its nodes and hears no input.
    HaylenResult (*hide)(void* self, HaylenHandle gui, HaylenError* error);
    // Returns whether a GUI shows.
    HaylenResult (*isVisible)(void* self, HaylenHandle gui, bool* result, HaylenError* error);
    // Has an anchor place a GUI from the next frame on, such as a name over a character of a world or a note on a map, in place of its placement. An anchored GUI draws at the size that its root measures, under the other GUIs of its layer. Fails with `invalid` for a GUI that a screen of the navigation shows.
    HaylenResult (*setAnchor)(void* self, HaylenHandle gui, HaylenObject anchor, HaylenError* error);
    // Lets the anchor of a GUI go, so the GUI lays out in its placement again.
    HaylenResult (*clearAnchor)(void* self, HaylenHandle gui, HaylenError* error);
    // Listens to the events of a GUI. They arrive at the next update of the UI after the GUI drew, so the listener may change or unmount any GUI and remove itself. The listener ends with its owner, with `removeListener` and once the GUI unmounted.
    HaylenResult (*listen)(void* self, HaylenHandle gui, HaylenString node, HaylenString event, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a listener.
    HaylenResult (*removeListener)(void* self, HaylenHandle listener, HaylenError* error);
    // Returns the box of a node in design units, as the last layout placed it.
    HaylenResult (*getBounds)(void* self, HaylenHandle gui, HaylenString node, HaylenRect* result, HaylenError* error);
    // Counts the mounted GUIs, those that the app mounts in any language and those of the screens of the navigation.
    uint32_t (*getCount)(void* self);
    // Listens to the events that the nodes of every GUI of the app report by themselves, those that the app, its scripts and other plugins mounted among them, now and later, such as an analytics or a tutorial does. Each event names its GUI by a handle that every function of the service takes. An event that a node reports only while somebody listens, such as `hover` or `key`, needs `listen` with the id of its node. The listener ends with its owner and with `removeListener`.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The service hears the events of one GUI at a time."
    HaylenResult (*listenAll)(void* self, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
} HaylenUiGuisTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiSurfacesTable`.
static const char HAYLEN_UI_SURFACES_SERVICE[] = "haylen.ui.Surfaces";

// The surfaces of the UI, each a render target or an output on another display where GUIs mount with a layout, a focus and an input of their own, such as the screen of a machine in a 3D world. The GUIs of a surface draw into its target in every frame, and whoever made it shows the target anywhere, such as in a material of 3D or a picture of 2D, and hands it the pointers that meet it there.
typedef struct HaylenUiSurfacesTable {
    // Makes a surface, where GUIs mount with the field `surface` of `Guis.Mount`.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenUiSurfacesOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a surface of an output of `haylen.platform.AppOutputs`, whose window hands its GUIs the pointer where the platform reports it. The surface closes with its output. Fails with `invalid` for an output that another surface shows.
    HaylenResult (*createOnOutput)(void* self, HaylenOwner owner, uint32_t output, const HaylenUiSurfacesOutputOptions* options, HaylenHandle* result, HaylenError* error);
    // Gives a surface another size, scale, safe area, color and name. A surface of another size draws into a new target, which `getTarget` hands out. Fails with `invalid` for the surface of an output.
    HaylenResult (*reshape)(void* self, HaylenHandle surface, const HaylenUiSurfacesOptions* options, HaylenError* error);
    // Returns what a surface is now.
    HaylenResult (*describe)(void* self, HaylenHandle surface, HaylenUiSurfacesDescription* result, HaylenError* error);
    // Returns a surface as an object of the registered type `Surface`, which reaches a script as the surface itself.
    HaylenResult (*getInstance)(void* self, HaylenHandle surface, HaylenInstance* result, HaylenError* error);
    // Takes a surface that a script or another plugin hands over as an object of the registered type `Surface`, and shares it. The end of the handle leaves a shared surface open. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns the render target that the GUIs of a surface draw into, which `haylen.graphics.RenderTargets` turns into a texture. Fails with `failed` while the surface has none.
    HaylenResult (*getTarget)(void* self, HaylenHandle surface, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets the GUIs of a surface draw into a target of the caller from the next frame on, such as an image that another part of the app shows. Fails with `invalid` for a target of another size and for the surface of an output.
    HaylenResult (*setSharedTarget)(void* self, HaylenHandle surface, HaylenHandle target, HaylenError* error);
    // Shows a surface that `hide` hid.
    HaylenResult (*show)(void* self, HaylenHandle surface, HaylenError* error);
    // Hides a surface whose target nobody sees, such as a panel behind the camera. Its GUIs keep their state, its target keeps its last image and neither costs a frame.
    HaylenResult (*hide)(void* self, HaylenHandle surface, HaylenError* error);
    // Gives a surface the keys, the gamepads and the remotes in place of the screen, until another call gives them to another one.
    HaylenResult (*focus)(void* self, HaylenHandle surface, HaylenError* error);
    // Tells where the target of a surface shows on the screen, so screen readers find its elements there. Fails with `invalid` for another count of corners than 4 or 0, for a corner that is not finite and for the surface of an output.
    HaylenResult (*setScreenCorners)(void* self, HaylenHandle surface, const HaylenVec2* corners, size_t cornersCount, HaylenError* error);
    // Hands the GUIs of a surface a pointer at once, such as where a ray from the camera meets the panel that shows the target.
    HaylenResult (*sendPointer)(void* self, HaylenHandle surface, const HaylenUiLayerPointer* pointer, bool* result, HaylenError* error);
    // Closes a surface, which unmounts its GUIs at the start of the next update of the UI.
    HaylenResult (*release)(void* self, HaylenHandle surface, HaylenError* error);
} HaylenUiSurfacesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiThemesTable`.
static const char HAYLEN_UI_THEMES_SERVICE[] = "haylen.ui.Themes";

// The themes that the GUIs draw with, among which the app picks the theme on screen by name. The UI keeps the name that the app picked, so it draws the theme `dark` once the last theme of that name leaves and shows a theme of the name again once one is added.
typedef struct HaylenUiThemesTable {
    // Builds a theme from its definition on top of another one and adds it under the name of the definition until its owner ends or it is removed. The theme added last under a name answers, and the one before it answers again once that one leaves, those of the engine included. The images, the fonts and the sounds of the theme are on the device, since the call never waits for the network.
    HaylenResult (*add)(void* self, HaylenString definition, HaylenString base, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a theme.
    HaylenResult (*remove)(void* self, HaylenHandle theme, HaylenError* error);
    // Puts the theme of a name on screen, as the default dark and light themes or a theme that the app added.
    HaylenResult (*setActive)(void* self, HaylenString name, const HaylenUiThemesChange* options, HaylenError* error);
    // Returns the name of the theme that the app chose.
    HaylenString (*getActive)(void* self);
    // Tells whether a change between two themes still moves.
    bool (*isMoving)(void* self);
} HaylenUiThemesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiNavigationTable`.
static const char HAYLEN_UI_NAVIGATION_SERVICE[] = "haylen.ui.Navigation";

// The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages.
typedef struct HaylenUiNavigationTable {
    // Tells whether a back of the system would act inside the app, such as popping a stack or dismissing a presentation, instead of leaving it.
    HaylenResult (*canGoBack)(void* self, bool* result, HaylenError* error);
    // Goes back through the layers from the top, as the back of the system does. A failure of the `back` hook of a screen fails the call.
    HaylenResult (*goBack)(void* self, bool* result, HaylenError* error);
    // Shows a message above every GUI, from a map of the properties of the message, such as `text` and `style`, which names a built-in style or one that `haylen.ui.MessageStyles` holds. The end of the owner lets the message go.
    HaylenResult (*showMessage)(void* self, HaylenVariant properties, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Changes what a message says and how it looks, such as the progress of a download, from a map of the properties that change, and a `duration` starts its time again.
    HaylenResult (*updateMessage)(void* self, HaylenHandle message, HaylenVariant properties, HaylenError* error);
    // Lets a message go: one that shows leaves the screen, and one that waits leaves the queue.
    HaylenResult (*dismissMessage)(void* self, HaylenHandle message, HaylenError* error);
    // Calls a listener on every event of a kind of a message, until the message left or the owner ends.
    HaylenResult (*listenMessage)(void* self, HaylenHandle message, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
    // Creates a stack that shows the screen on its top in the area of a node of a GUI and moves the screens of each change there while the GUI around it stays.
    HaylenResult (*createStack)(void* self, const HaylenUiNavigationStack* options, HaylenHandle* result, HaylenError* error);
    // Puts a screen on top of a stack.
    HaylenResult (*push)(void* self, HaylenHandle stack, HaylenObject screen, const HaylenUiNavigationTransition* transition, HaylenError* error);
    // Takes the screen on top of a stack away, unless it is the root.
    HaylenResult (*pop)(void* self, HaylenHandle stack, const HaylenUiNavigationTransition* transition, HaylenError* error);
    // Takes every screen of a stack but its root away.
    HaylenResult (*popToRoot)(void* self, HaylenHandle stack, const HaylenUiNavigationTransition* transition, HaylenError* error);
    // Puts a screen in place of the screen on top of a stack.
    HaylenResult (*replace)(void* self, HaylenHandle stack, HaylenObject screen, const HaylenUiNavigationTransition* transition, HaylenError* error);
    // Chooses whether a finger from the edge goes back in the stacks that do not choose for themselves, such as those of tabs and splits.
    HaylenResult (*setEdgeBack)(void* self, uint32_t value, HaylenError* error);
    // Closes a stack and removes its screens, whose handle then goes stale.
    HaylenResult (*closeStack)(void* self, HaylenHandle stack, HaylenError* error);
    // Creates tabs that each keep a stack of their own in the area of a node of a GUI, where only the stack of the selected tab shows.
    HaylenResult (*createTabs)(void* self, const HaylenUiNavigationTabs* options, HaylenHandle* result, HaylenError* error);
    // Shows the stack of a tab, or pops it to its root when the tab already shows.
    HaylenResult (*selectTab)(void* self, HaylenHandle tabs, HaylenString id, HaylenError* error);
    // Returns the stack of a tab, which `push` and the other changes of a stack take.
    HaylenResult (*getTabStack)(void* self, HaylenHandle tabs, HaylenString id, HaylenHandle* result, HaylenError* error);
    // Closes tabs and their stacks, whose handles then go stale.
    HaylenResult (*closeTabs)(void* self, HaylenHandle tabs, HaylenError* error);
    // Creates a split that shows a list and its detail in two areas, or as one stack while it is collapsed.
    HaylenResult (*createSplit)(void* self, const HaylenUiNavigationSplit* options, HaylenHandle* result, HaylenError* error);
    // Shows a screen as the detail of a split in place of the detail before it.
    HaylenResult (*showDetail)(void* self, HaylenHandle split, HaylenObject screen, const HaylenUiNavigationTransition* transition, HaylenError* error);
    // Takes the detail of a split away, so it shows its placeholder.
    HaylenResult (*clearDetail)(void* self, HaylenHandle split, const HaylenUiNavigationTransition* transition, HaylenError* error);
    // Expands or collapses a split, such as when the layout of the app leaves no room for the detail area.
    HaylenResult (*setSplitLayout)(void* self, HaylenHandle split, uint32_t layout, HaylenError* error);
    // Returns the stack of the list of a split, which holds the detail screens too while the split is collapsed.
    HaylenResult (*getSplitStack)(void* self, HaylenHandle split, HaylenHandle* result, HaylenError* error);
    // Closes a split and its stacks, whose handle then goes stale.
    HaylenResult (*closeSplit)(void* self, HaylenHandle split, HaylenError* error);
    // Shows a screen over every GUI as a sheet, a full screen cover, a dialog, a drawer or a popover.
    HaylenResult (*present)(void* self, const HaylenUiNavigationPresentation* options, HaylenHandle* result, HaylenError* error);
    // Dismisses a presentation with its transition, whose handle goes stale once it left.
    HaylenResult (*dismiss)(void* self, HaylenHandle presentation, HaylenError* error);
} HaylenUiNavigationTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiRoutersTable`.
static const char HAYLEN_UI_ROUTERS_SERVICE[] = "haylen.ui.Routers";

// The routes of an app or of a plugin, which turn a link or a location into the state of the navigation: the selected tab, the screens of its stack with their parents under them, the detail of a split and the presentations. Each route has a path of segments, some of which are typed parameters, such as `artist/{id:integer}`, and names no screen itself: the plugin makes the screen of a route from its parameters as the router asks for it.
typedef struct HaylenUiRoutersTable {
    // Makes a router over the tabs or the stack of `haylen.ui.Navigation`. Fails with `invalid` for no tabs and no stack or both, a route without a name or a path, a name that two routes take, a parent or a tab that is not there and a path that does not read.
    HaylenResult (*create)(void* self, HaylenOwner owner, HaylenObject screens, const HaylenUiRoutersOptions* options, HaylenHandle* result, HaylenError* error);
    // Builds the state that a link or a location opens: dismisses the modal presentations, selects the tab of its route, sets the stack to its root with the screens of the route and its parents, and shows the detail or presents the screen of a route that does. Fails with `invalid` for a link that no route matches.
    HaylenResult (*open)(void* self, HaylenHandle router, HaylenString link, const HaylenUiNavigationTransition* transition, HaylenError* error);
    // Shows the screen of a location in the flow that shows now: pushes it on the stack of the selected tab, shows it as a detail or presents it. Fails with `invalid` for a location that no route matches.
    HaylenResult (*push)(void* self, HaylenHandle router, HaylenString location, const HaylenUiNavigationTransition* transition, HaylenError* error);
    // Returns the route that a link or a location matches, without opening it. Fails with `invalid` for a parameter of the query whose text does not read as its type.
    HaylenResult (*match)(void* self, HaylenHandle router, HaylenString link, HaylenUiRoutersMatch* result, HaylenError* error);
    // Returns the location that the router showed a screen for, such as for a link that the person shares, or an empty text for a screen that it did not show. The text stays valid until the next call.
    HaylenResult (*getLocation)(void* self, HaylenHandle router, HaylenObject screen, HaylenString* result, HaylenError* error);
    // Returns the state of the navigation, the selected tab with the locations of the screens of every stack, of the details and of the presentations, which stays valid until the next call.
    HaylenResult (*save)(void* self, HaylenHandle router, HaylenVariant* result, HaylenError* error);
    // Builds a state of `save` again and leaves out the locations that no route matches anymore.
    HaylenResult (*restore)(void* self, HaylenHandle router, HaylenVariant state, HaylenError* error);
    // Returns the link that waits for a screen that kept its place in its `back` hook, which the router opens once that screen left, or an empty text when none waits. The text stays valid until the next call.
    HaylenResult (*getWaitingLink)(void* self, HaylenHandle router, HaylenString* result, HaylenError* error);
    // Drops the link that waits, so the navigation stays as it is, such as once the person chose to go on with a draft.
    HaylenResult (*dropWaitingLink)(void* self, HaylenHandle router, HaylenError* error);
    // Closes a router, which opens no more links and keeps no more state, and removes the screens that it presented. The screens that it showed in stacks, tabs and splits stay.
    HaylenResult (*release)(void* self, HaylenHandle router, HaylenError* error);
} HaylenUiRoutersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiNavigationEffectsTable`.
static const char HAYLEN_UI_NAVIGATION_EFFECTS_SERVICE[] = "haylen.ui.NavigationEffects";

// The effects that the transitions of the navigation name, the built-in `slide`, `fade`, `rise` and `none` and those that the app and its plugins add. The effect added last for a name answers, so a plugin covers a built-in effect, and the one before it answers again once it leaves. A transition that started keeps its effect and ends at once if that effect leaves before it ends.
typedef struct HaylenUiNavigationEffectsTable {
    // Adds an effect under a name and an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject effect, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an effect, so its name answers with the effect added before it.
    HaylenResult (*remove)(void* self, HaylenHandle effect, HaylenError* error);
} HaylenUiNavigationEffectsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiPresentationStylesTable`.
static const char HAYLEN_UI_PRESENTATION_STYLES_SERVICE[] = "haylen.ui.PresentationStyles";

// The styles that presentations name, the built-in `sheet`, `fullScreen`, `dialog`, `drawer` and `popover` and those that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it leaves. A presentation keeps the style it was presented with and leaves at once if that style leaves before it.
typedef struct HaylenUiPresentationStylesTable {
    // Adds a style under a name and an owner whose end removes it. The service reads the traits of the style as it adds it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject style, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a style, so its name answers with the style added before it.
    HaylenResult (*remove)(void* self, HaylenHandle style, HaylenError* error);
} HaylenUiPresentationStylesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiMessageStylesTable`.
static const char HAYLEN_UI_MESSAGE_STYLES_SERVICE[] = "haylen.ui.MessageStyles";

// The styles that messages name, the built-in `toast`, `snackbar` and `banner` and those that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it leaves. A message keeps the traits of its style from the moment it is shown, so a style that leaves changes no message that shows.
typedef struct HaylenUiMessageStylesTable {
    // Adds a style under a name and an owner whose end removes it. The service reads the traits of the style as it adds it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject style, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a style, so its name answers with the style added before it.
    HaylenResult (*remove)(void* self, HaylenHandle style, HaylenError* error);
} HaylenUiMessageStylesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiComponentKindsTable`.
static const char HAYLEN_UI_COMPONENT_KINDS_SERVICE[] = "haylen.ui.ComponentKinds";

// The kinds of nodes that plugins add to the UI, which the trees of the GUIs name like the built-in kinds, such as `{"kind": "gauge", "level": 0.5}`, and the kinds that replace a built-in kind of the same name while they live. A kind of a plugin or an app that takes the name of a built-in kind without replacing it answers that name, and the full name, such as `haylen.button`, always means the built-in kind or the one that replaces it.
typedef struct HaylenUiComponentKindsTable {
    // Adds a kind under an owner whose end removes it, after which trees no longer build it while its nodes on screen stay until their GUI unmounts. Every property of the registered type becomes a property of the kind, which lays the node out again and paints it when it changes. A kind that replaces a built-in kind builds every node of that name until it leaves, when the built-in kind builds them again.
    HaylenResult (*add)(void* self, HaylenString kind, const HaylenUiComponentKindsDescription* description, HaylenObject component, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a kind.
    HaylenResult (*remove)(void* self, HaylenHandle component, HaylenError* error);
    // Reports an event of a node of a kind that a plugin added, such as the `change` of a knob that the person turned, which the app hears as it hears the events of the built-in kinds: the handlers of scripts, `ui.on` and the listeners of `haylen.ui.Guis`. The events arrive at the next update. The node writes the properties of `playerProperties` into the fields that it binds first, and it lays out and paints again, since its kind changed it. The kind calls it while it hears an input as well as at any other time, and a node inside a collection cell reports the event as one of the collection. Fails with `notFound` for an object of no node and with `invalid` for an event that the kind does not name, for a field that every event has, such as `name`, and for a node that belongs to no GUI or whose cell shows no item now.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*emit)(void* self, HaylenInstance node, HaylenString event, HaylenVariant value, HaylenError* error);
    // Writes every kind of node into the sink in the order of their names, those of the engine, of plugins and of scripts alike, such as an editor does to offer them. The registered type of each one names its properties, which `haylen.core.Types` describes.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The service lists no kinds."
    HaylenResult (*listKinds)(void* self, HaylenSink kinds, HaylenError* error);
} HaylenUiComponentKindsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiFilePreviewsTable`.
static const char HAYLEN_UI_FILE_PREVIEWS_SERVICE[] = "haylen.ui.FilePreviews";

// The views that a `filePreview` shows a file of the package with, by the asset type of the file: the image view for textures and vector images, the sound view for sounds, the video view for videos, the model view for models, and those that apps and plugins add. The view added last for a type answers, and the one before it answers again once that one leaves.
typedef struct HaylenUiFilePreviewsTable {
    // Shows the files of an asset type with a view until its owner ends or it is removed. The file previews that are built or that change their file afterwards take it.
    HaylenResult (*add)(void* self, HaylenString type, const HaylenUiFilePreviewsView* view, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a view.
    HaylenResult (*remove)(void* self, HaylenHandle view, HaylenError* error);
} HaylenUiFilePreviewsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiLayersTable`.
static const char HAYLEN_UI_LAYERS_SERVICE[] = "haylen.ui.Layers";

// The layers that plugins add to the layer stack of the UI.
typedef struct HaylenUiLayersTable {
    // Adds a layer at an order under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject layer, int32_t order, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a layer.
    HaylenResult (*remove)(void* self, HaylenHandle layer, HaylenError* error);
} HaylenUiLayersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiAccessibilityProvidersTable`.
static const char HAYLEN_UI_ACCESSIBILITY_PROVIDERS_SERVICE[] = "haylen.ui.AccessibilityProviders";

// The providers of what screen readers read for what plugins draw without nodes of the UI.
typedef struct HaylenUiAccessibilityProvidersTable {
    // Adds a provider under an owner whose end removes it, whose elements join the tree of the UI as a group.
    HaylenResult (*add)(void* self, HaylenString label, HaylenObject provider, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a provider.
    HaylenResult (*remove)(void* self, HaylenHandle provider, HaylenError* error);
} HaylenUiAccessibilityProvidersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiPropertyEditorsTable`.
static const char HAYLEN_UI_PROPERTY_EDITORS_SERVICE[] = "haylen.ui.PropertyEditors";

// The editors that tools, such as the `inspector`, show the values of properties with, those of the engine for every kind of value and every value of a style and those that apps and plugins add. The editor of the name of a property answers before the editors of its type, and among the editors that match, the one added last that accepts the value answers.
typedef struct HaylenUiPropertyEditorsTable {
    // Adds an editor until its owner ends or it is removed.
    HaylenResult (*add)(void* self, const HaylenUiPropertyEditorsMatch* match, HaylenVariant cell, HaylenObject editor, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an editor.
    HaylenResult (*remove)(void* self, HaylenHandle editor, HaylenError* error);
} HaylenUiPropertyEditorsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiTextInputSessionsTable`.
static const char HAYLEN_UI_TEXT_INPUT_SESSIONS_SERVICE[] = "haylen.ui.TextInputSessions";

// The fields of text that plugins draw themselves, which take the text input of the platform from the fields of the GUIs while their session lasts, one at a time.
typedef struct HaylenUiTextInputSessionsTable {
    // Begins the session of a field, which ends the session of any other field of a plugin and the editing of the fields of the GUIs and asks the platform for its text input, until the session is removed, its owner ends or the editing ends. Where the platform has no native field, as on the desktops, the session edits the text from the characters and the keys of the window, with the input methods of the system, as a field of the GUIs does. The session keeps the history of the field, so an undo and a redo of the person reach the plugin as an edit, until the plugin tells `canUndo` or `canRedo` in the field. From then on the history is the one of the plugin, and its session hears the actions `undo` and `redo`.
    HaylenResult (*add)(void* self, const HaylenPlatformTextInputField* field, HaylenObject session, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Tells the platform what changed of the field of a session, such as its text that the plugin changed itself, with a revision that grew, or its place.
    HaylenResult (*update)(void* self, HaylenHandle session, const HaylenPlatformTextInputField* field, HaylenError* error);
    // Ends a session, which closes the text input of the platform while the field of the session still holds it.
    HaylenResult (*remove)(void* self, HaylenHandle session, HaylenError* error);
} HaylenUiTextInputSessionsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiLanguageProvidersTable`.
static const char HAYLEN_UI_LANGUAGE_PROVIDERS_SERVICE[] = "haylen.ui.LanguageProviders";

// The providers of the language services of the code editors, each for the name of a language that the editors take from their `language` or the extension of their document. The provider added last for a language answers, and the one before it answers again once it leaves.
typedef struct HaylenUiLanguageProvidersTable {
    // Adds a provider for a language under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenString language, HaylenObject provider, const HaylenUiLanguageProviderCapabilities* capabilities, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a provider, so the editors of its language ask the one added before it.
    HaylenResult (*remove)(void* self, HaylenHandle provider, HaylenError* error);
} HaylenUiLanguageProvidersTable;

#ifdef __cplusplus
}
#endif
