// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `954591c573c7397ce8d64418208a6d65ceb3fa151a42a7b6c361f04e1d03d32f`.
#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The text of the engine: the formats of the font files that fonts read, the shapers that turn the letters of a run into the glyphs of a font, the language segmenters that change the scripts, the characters and the line breaks of text by the rules of a language, the families of the font library that names find, and the effects and icons that rich text markup names.

// One glyph of the tag, whose `offset`, `color` and `visible` the effect changes in place, while the engine reads nothing back from the other fields.
typedef struct HaylenTextEffectGlyph {
    HaylenStruct header;
    uint32_t index;
    uint32_t character;
    uint32_t codePoint;
    HaylenVec2 position;
    HaylenVec2 offset;
    HaylenColor color;
    bool visible;
} HaylenTextEffectGlyph;

// The id of the type of `HaylenTextEffectGlyph`, the hash of `haylen.text.Effect.Glyph`.
static const uint64_t HAYLEN_TEXT_EFFECT_GLYPH_TYPE = 0x028A2E9AEE3BDB3CULL;

// The glyphs of one tag in one frame.
typedef struct HaylenTextEffectRun {
    HaylenStruct header;
    double time;
    HaylenTextEffectGlyph* glyphs;
    size_t glyphsCount;
} HaylenTextEffectRun;

// The id of the type of `HaylenTextEffectRun`, the hash of `haylen.text.Effect.Run`.
static const uint64_t HAYLEN_TEXT_EFFECT_RUN_TYPE = 0xB07373CC7A5FB537ULL;

// What a segment of an outline draws from the end of the segment before it.
enum HaylenTextFontFaceCurve { HAYLEN_TEXT_FONT_FACE_CURVE_MOVE = 0, HAYLEN_TEXT_FONT_FACE_CURVE_LINE = 1, HAYLEN_TEXT_FONT_FACE_CURVE_QUADRATIC = 2, HAYLEN_TEXT_FONT_FACE_CURVE_CUBIC = 3 };

// The size of the face and the heights of its lines.
typedef struct HaylenTextFontFaceMetrics {
    HaylenStruct header;
    int32_t unitsPerEm;
    uint32_t glyphCount;
    int32_t ascender;
    int32_t descender;
    int32_t lineGap;
} HaylenTextFontFaceMetrics;

// The id of the type of `HaylenTextFontFaceMetrics`, the hash of `haylen.text.FontFace.Metrics`.
static const uint64_t HAYLEN_TEXT_FONT_FACE_METRICS_TYPE = 0x09A95569692892FEULL;

// The measures of a glyph.
typedef struct HaylenTextFontFaceGlyph {
    HaylenStruct header;
    int32_t advance;
    int32_t left;
    int32_t bottom;
    int32_t right;
    int32_t top;
    bool colored;
} HaylenTextFontFaceGlyph;

// The id of the type of `HaylenTextFontFaceGlyph`, the hash of `haylen.text.FontFace.Glyph`.
static const uint64_t HAYLEN_TEXT_FONT_FACE_GLYPH_TYPE = 0xB66BF546451D963DULL;

// One segment of an outline.
typedef struct HaylenTextFontFaceSegment {
    HaylenStruct header;
    uint32_t curve;
    HaylenVec2 to;
    HaylenVec2 first;
    HaylenVec2 second;
} HaylenTextFontFaceSegment;

// The id of the type of `HaylenTextFontFaceSegment`, the hash of `haylen.text.FontFace.Segment`.
static const uint64_t HAYLEN_TEXT_FONT_FACE_SEGMENT_TYPE = 0x3C089EB5695E77AEULL;

// What a format makes of a file.
enum HaylenTextFontFormatKind { HAYLEN_TEXT_FONT_FORMAT_KIND_OPEN_TYPE = 0, HAYLEN_TEXT_FONT_FORMAT_KIND_FACE = 1 };

// One extension of the files of the format.
typedef struct HaylenTextFontFormatExtension {
    HaylenStruct header;
    HaylenString text;
} HaylenTextFontFormatExtension;

// The id of the type of `HaylenTextFontFormatExtension`, the hash of `haylen.text.FontFormat.Extension`.
static const uint64_t HAYLEN_TEXT_FONT_FORMAT_EXTENSION_TYPE = 0xEBD0C7BEA5B61AC0ULL;

// The next bytes of an unpacked font.
typedef struct HaylenTextFontFormatChunk {
    HaylenStruct header;
    HaylenBytes data;
} HaylenTextFontFormatChunk;

// The id of the type of `HaylenTextFontFormatChunk`, the hash of `haylen.text.FontFormat.Chunk`.
static const uint64_t HAYLEN_TEXT_FONT_FORMAT_CHUNK_TYPE = 0xC94F9F1F74C84D5CULL;

// What a line may do at a place of the text.
enum HaylenTextLanguageSegmenterBreakKind { HAYLEN_TEXT_LANGUAGE_SEGMENTER_BREAK_KIND_OVERFLOW = 0, HAYLEN_TEXT_LANGUAGE_SEGMENTER_BREAK_KIND_ALLOWED = 1, HAYLEN_TEXT_LANGUAGE_SEGMENTER_BREAK_KIND_MANDATORY = 2, HAYLEN_TEXT_LANGUAGE_SEGMENTER_BREAK_KIND_HYPHENATED = 3 };

// A part of the text in one script.
typedef struct HaylenTextLanguageSegmenterScriptRun {
    HaylenStruct header;
    uint32_t from;
    uint32_t to;
    HaylenString script;
} HaylenTextLanguageSegmenterScriptRun;

// The id of the type of `HaylenTextLanguageSegmenterScriptRun`, the hash of `haylen.text.LanguageSegmenter.ScriptRun`.
static const uint64_t HAYLEN_TEXT_LANGUAGE_SEGMENTER_SCRIPT_RUN_TYPE = 0x58D7A1FBF69CE5B5ULL;

// Where a character that a person sees starts, a letter with its marks or a whole emoji sequence, which a caret and a cut never split.
typedef struct HaylenTextLanguageSegmenterCharacterStart {
    HaylenStruct header;
    uint32_t offset;
} HaylenTextLanguageSegmenterCharacterStart;

// The id of the type of `HaylenTextLanguageSegmenterCharacterStart`, the hash of `haylen.text.LanguageSegmenter.CharacterStart`.
static const uint64_t HAYLEN_TEXT_LANGUAGE_SEGMENTER_CHARACTER_START_TYPE = 0xB2D1732D1A55EEDEULL;

// A place where a line may end and the next one start.
typedef struct HaylenTextLanguageSegmenterLineBreak {
    HaylenStruct header;
    uint32_t offset;
    uint32_t kind;
} HaylenTextLanguageSegmenterLineBreak;

// The id of the type of `HaylenTextLanguageSegmenterLineBreak`, the hash of `haylen.text.LanguageSegmenter.LineBreak`.
static const uint64_t HAYLEN_TEXT_LANGUAGE_SEGMENTER_LINE_BREAK_TYPE = 0xDFA6FD72069EA048ULL;

// The font that draws a run.
typedef struct HaylenTextShaperFont {
    HaylenStruct header;
    uint64_t id;
    HaylenBytes file;
    uint32_t face;
    uint32_t unitsPerEm;
    uint32_t glyphCount;
} HaylenTextShaperFont;

// The id of the type of `HaylenTextShaperFont`, the hash of `haylen.text.Shaper.Font`.
static const uint64_t HAYLEN_TEXT_SHAPER_FONT_TYPE = 0x61FA0F81C4AAC967ULL;

// A run of text in one script, language and direction, inside its paragraph.
typedef struct HaylenTextShaperRun {
    HaylenStruct header;
    const uint32_t* text;
    size_t textCount;
    uint32_t begin;
    uint32_t end;
    uint32_t script;
    HaylenString language;
    bool rightToLeft;
    bool ligatures;
} HaylenTextShaperRun;

// The id of the type of `HaylenTextShaperRun`, the hash of `haylen.text.Shaper.Run`.
static const uint64_t HAYLEN_TEXT_SHAPER_RUN_TYPE = 0x01476C9D39B7687FULL;

// A glyph of a shaped run, with its lengths in font units and y pointing up.
typedef struct HaylenTextShaperGlyph {
    HaylenStruct header;
    uint32_t glyph;
    uint32_t cluster;
    float advance;
    HaylenVec2 offset;
} HaylenTextShaperGlyph;

// The id of the type of `HaylenTextShaperGlyph`, the hash of `haylen.text.Shaper.Glyph`.
static const uint64_t HAYLEN_TEXT_SHAPER_GLYPH_TYPE = 0x11EB987EA8739D84ULL;

// The fonts of a family, each the path of a font asset, such as `@brand-kit/fonts/text.ttf`, or an empty text for a face that the family lacks, which the engine draws from a face it has.
typedef struct HaylenTextFontFamiliesFamily {
    HaylenStruct header;
    HaylenString regular;
    HaylenString bold;
    HaylenString italic;
    HaylenString boldItalic;
    HaylenString mono;
    const HaylenString* fallbacks;
    size_t fallbacksCount;
    bool withoutSystemFonts;
} HaylenTextFontFamiliesFamily;

// The id of the type of `HaylenTextFontFamiliesFamily`, the hash of `haylen.text.FontFamilies.Family`.
static const uint64_t HAYLEN_TEXT_FONT_FAMILIES_FAMILY_TYPE = 0x5B147F07987A48EAULL;

// The picture of an icon.
typedef struct HaylenTextIconsIcon {
    HaylenStruct header;
    HaylenString path;
    HaylenRect source;
    HaylenVec2 size;
    HaylenHandle texture;
} HaylenTextIconsIcon;

// The id of the type of `HaylenTextIconsIcon`, the hash of `haylen.text.Icons.Icon`.
static const uint64_t HAYLEN_TEXT_ICONS_ICON_TYPE = 0xA88DC52178794270ULL;

// An animation that rich text runs over the glyphs inside its tag, such as `[wave]`, which `Effects` holds.
typedef struct HaylenTextEffectTable {
    // Moves, colors and hides the glyphs of a tag for the time of the run. The effect runs once for each of its tags in every frame, so it allocates nothing, and it reads the time instead of counting frames, since the same time always gives the same picture.
    HaylenResult (*apply)(void* self, const HaylenTextEffectRun* run, HaylenObject parameters, HaylenError* error);
} HaylenTextEffectTable;

// The attributes of the tag that an effect of rich text runs for, such as the `amp` of `[wave amp=20]`, where a value given as `[name=value]` is the attribute `value`. The engine hands them to the effect for the duration of a call.
typedef struct HaylenTextEffectParametersTable {
    // Tells whether the tag gives an attribute.
    bool (*has)(void* self, HaylenString key);
    // Returns an attribute as the markup writes it, or an empty text when the tag leaves it out.
    HaylenString (*getText)(void* self, HaylenString key);
    // Returns an attribute as a number, failing with `invalid` when it holds something else.
    HaylenResult (*getNumber)(void* self, HaylenString key, float byDefault, float* result, HaylenError* error);
    // Returns an attribute as a color, such as `red` or `#RRGGBB`, failing with `invalid` when it holds something else.
    HaylenResult (*getColor)(void* self, HaylenString key, HaylenColor byDefault, HaylenColor* result, HaylenError* error);
} HaylenTextEffectParametersTable;

// One face of a font file whose format holds its glyphs in a way of its own, which a `FontFormat` opens. Every length is in font units, with y pointing up from the baseline, and the glyph 0 is the glyph of missing characters. Any thread calls a face, so what it holds never changes, and the engine lets it go once with `release`.
typedef struct HaylenTextFontFaceTable {
    // Returns the size of the face and the heights of its lines.
    HaylenResult (*getMetrics)(void* self, HaylenTextFontFaceMetrics* result, HaylenError* error);
    // Returns the glyph of a code point, or 0 for a code point that the face lacks.
    HaylenResult (*findGlyph)(void* self, uint32_t codePoint, uint32_t* result, HaylenError* error);
    // Measures a glyph.
    HaylenResult (*measure)(void* self, uint32_t glyph, HaylenTextFontFaceGlyph* result, HaylenError* error);
    // Writes the segments of the outline of a glyph into the sink in order, each contour from its `move`.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The face draws no outlines, so every glyph that it draws is a colored one."
    HaylenResult (*drawOutline)(void* self, uint32_t glyph, HaylenSink segments, HaylenError* error);
    // Paints a colored glyph so its box fills an image, in RGBA8 pixels of sRGB with straight alpha from the top row. The engine asks for each size that the glyph draws at.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The face paints no colored glyphs."
    HaylenResult (*paint)(void* self, uint32_t glyph, int32_t width, int32_t height, varn_dataview* target, HaylenError* error);
    // Lets the face go, after which nothing calls it.
    void (*release)(void* self);
} HaylenTextFontFaceTable;

// Reads the font files of one format, such as a packed web font or a font of drawn emoji, which `FontFormats` holds. A format either unpacks its files into the bytes of an OpenType font, which the engine reads as any font, or opens a face of its own. Any thread calls a format, so it keeps no state of a file.
typedef struct HaylenTextFontFormatTable {
    // Writes the extensions of the files of the format into the sink.
    void (*listExtensions)(void* self, HaylenSink extensions);
    // Tells from the bytes of a file whether the format reads it.
    HaylenResult (*recognizes)(void* self, HaylenBytes file, bool* result, HaylenError* error);
    // Tells what the format makes of a file that it recognized.
    HaylenResult (*getKind)(void* self, HaylenBytes file, uint32_t* result, HaylenError* error);
    // Writes the bytes of the OpenType font that a file of the kind `openType` packs into the sink, in order, failing with `failed` for data that does not unpack.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The format packs no OpenType font."
    HaylenResult (*unpack)(void* self, HaylenBytes file, HaylenSink chunks, HaylenError* error);
    // Opens a face of a file of the kind `face`, failing with `failed` for data that does not read or for a face that the file lacks.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The format opens no face."
    HaylenResult (*open)(void* self, HaylenBytes file, uint32_t index, HaylenObject* result, HaylenError* error);
} HaylenTextFontFormatTable;

// Changes how the engine splits text, by the rules of a language that Unicode leaves to a dictionary, such as where the words of Khmer or Lao break, which `LanguageSegmenters` holds. Each function gets what the engine and the segmenters added before found, and either returns false to leave it as it is or writes the whole list that replaces it and returns true. Every place is an offset in bytes of the UTF-8 text, at the start of a code point.
typedef struct HaylenTextLanguageSegmenterTable {
    // Changes the scripts of the runs of a paragraph, which pick the rules of its shaping. The runs that the segmenter writes cover the whole text in order.
    // The pointer may be null. The runs keep the scripts that Unicode gives their characters.
    HaylenResult (*segmentScripts)(void* self, HaylenString text, const HaylenTextLanguageSegmenterScriptRun* found, size_t foundCount, HaylenSink runs, bool* result, HaylenError* error);
    // Changes where the characters of a paragraph start.
    // The pointer may be null. The characters start where Unicode starts them.
    HaylenResult (*segmentCharacters)(void* self, HaylenString text, const HaylenTextLanguageSegmenterCharacterStart* found, size_t foundCount, HaylenSink starts, bool* result, HaylenError* error);
    // Changes where the lines of a paragraph may break.
    // The pointer may be null. The lines break where the rules of Unicode break them.
    HaylenResult (*segmentLines)(void* self, HaylenString text, HaylenString language, const HaylenTextLanguageSegmenterLineBreak* found, size_t foundCount, HaylenSink breaks, bool* result, HaylenError* error);
} HaylenTextLanguageSegmenterTable;

// Turns the letters of runs of text into the glyphs of a font, in place of the shaper of the engine, which `Shapers` holds, such as a shaper of a script with rules of its own or one that uses the text system of the platform.
typedef struct HaylenTextShaperTable {
    // Shapes a run, writing its glyphs into the sink from left to right as they show, or returns false to leave the run to the shaper added before, and in the end to the engine.
    HaylenResult (*shape)(void* self, const HaylenTextShaperFont* font, const HaylenTextShaperRun* run, HaylenSink glyphs, bool* result, HaylenError* error);
    // Tells that a font ended or read another file, so the shaper lets go of what it kept under its id, if it kept anything.
    // The pointer may be null. A call then does nothing.
    void (*releaseFont)(void* self, uint64_t font);
} HaylenTextShaperTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTextEffectsTable`.
static const char HAYLEN_TEXT_EFFECTS_SERVICE[] = "haylen.text.Effects";

// The effects that tags of rich text such as `[wave]` run, next to the effects of the engine. An effect that takes the name of one of the engine answers it, and the full name, such as `[haylen.wave]`, always runs the one of the engine.
typedef struct HaylenTextEffectsTable {
    // Adds an effect under the name of its tag until its owner ends or it is removed. The effect added last under a name answers, and the one before it answers again once that one ends. Text that already shows the tag follows from its next frame, and shows plain glyphs in it while no effect answers.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject effect, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an effect.
    HaylenResult (*remove)(void* self, HaylenHandle effect, HaylenError* error);
} HaylenTextEffectsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTextFontFamiliesTable`.
static const char HAYLEN_TEXT_FONT_FAMILIES_SERVICE[] = "haylen.text.FontFamilies";

// The families of fonts that names find, in a theme, a `[font]` tag of rich text and a draw. The name `default` is the family that text without a font draws with, and `monospace` the one of code, and a plugin replaces either of them, as it replaces any family, by adding a family under its name.
typedef struct HaylenTextFontFamiliesTable {
    // Loads the fonts of a family and adds it under a name until its owner ends or it is removed. The family added last under a name answers, and the one before it answers again once it ends. The fonts are on the device, since the call never waits for the network.
    HaylenResult (*add)(void* self, HaylenString name, const HaylenTextFontFamiliesFamily* family, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a family.
    HaylenResult (*remove)(void* self, HaylenHandle family, HaylenError* error);
} HaylenTextFontFamiliesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTextFontFormatsTable`.
static const char HAYLEN_TEXT_FONT_FORMATS_SERVICE[] = "haylen.text.FontFormats";

// The formats of font files, which every font that the engine reads goes through, the fonts of the system included, starting with the format of the engine, of TrueType and OpenType fonts and collections. A file that a format of a plugin recognizes reads through it before the engine, the format added last first.
typedef struct HaylenTextFontFormatsTable {
    // Adds a format until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenObject format, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a format. The fonts that it opened stay.
    HaylenResult (*remove)(void* self, HaylenHandle format, HaylenError* error);
} HaylenTextFontFormatsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTextIconsTable`.
static const char HAYLEN_TEXT_ICONS_SERVICE[] = "haylen.text.Icons";

// The icons that `[icon=name]` shows inside a rich text, such as the buttons of a gamepad.
typedef struct HaylenTextIconsTable {
    // Adds an icon of a texture, or of the image of a path, which it loads, under a name until its owner ends or it is removed. An icon with both a path and a texture, or with neither, or whose source or size is negative or not finite, is `invalid`. The icon added last under a name answers, and the one before it answers again once that one ends. Text that shows the icon lays out again. The image of a path is on the device, since the call never waits for the network.
    HaylenResult (*add)(void* self, HaylenString name, const HaylenTextIconsIcon* icon, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an icon.
    HaylenResult (*remove)(void* self, HaylenHandle icon, HaylenError* error);
} HaylenTextIconsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTextLanguageSegmentersTable`.
static const char HAYLEN_TEXT_LANGUAGE_SEGMENTERS_SERVICE[] = "haylen.text.LanguageSegmenters";

// The language segmenters, which change what the Unicode rules of the engine find in every text that the engine lays out, in the order they were added, after the one of the engine for Thai. Text that is laid out already is laid out again once a segmenter is added or leaves.
typedef struct HaylenTextLanguageSegmentersTable {
    // Adds a segmenter until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenObject segmenter, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a segmenter.
    HaylenResult (*remove)(void* self, HaylenHandle segmenter, HaylenError* error);
} HaylenTextLanguageSegmentersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenTextShapersTable`.
static const char HAYLEN_TEXT_SHAPERS_SERVICE[] = "haylen.text.Shapers";

// The shapers of text, which each run of text asks from the one added last, and which leave to the engine the runs that none of them shapes. Bitmap fonts set one glyph for each letter and ask no shaper. Text that is laid out already is laid out again once a shaper is added or leaves.
typedef struct HaylenTextShapersTable {
    // Adds a shaper until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenObject shaper, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a shaper.
    HaylenResult (*remove)(void* self, HaylenHandle shaper, HaylenError* error);
} HaylenTextShapersTable;

#ifdef __cplusplus
}
#endif
