#include "HyphensPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenText.h"

// What the plugin keeps for one engine, which its definition points to: the segmenters of the text and its own.
typedef struct HyphensState {
    HaylenServiceRequirement requirements[1];
    HaylenObject segmenters;
    HaylenHandle added;
} HyphensState;

static HaylenString hyphensText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static bool hyphensIsVowel(char letter) {
    return letter == 'a' || letter == 'e' || letter == 'i' || letter == 'o' || letter == 'u';
}

static bool hyphensIsConsonant(char letter) {
    return letter >= 'a' && letter <= 'z' && !hyphensIsVowel(letter);
}

static void hyphensWrite(HaylenSink breaks, uint32_t offset, uint32_t kind) {
    HaylenTextLanguageSegmenterLineBreak place;
    memset(&place, 0, sizeof place);
    place.header.type = HAYLEN_TEXT_LANGUAGE_SEGMENTER_LINE_BREAK_TYPE;
    place.offset = offset;
    place.kind = kind;
    breaks.write(breaks.user, &place);
}

// The breaks that the engine found stay, and the ones between syllables join them in the order of the text.
static HaylenResult hyphensSegmentLines(void* self, HaylenString text, HaylenString language, const HaylenTextLanguageSegmenterLineBreak* found, size_t foundCount, HaylenSink breaks, bool* result, HaylenError* error) {
    size_t next = 0;
    (void)self;
    (void)language;
    (void)error;
    for (size_t offset = 1; offset <= text.size; ++offset) {
        const bool syllable = offset + 1 < text.size && hyphensIsVowel(text.data[offset - 1]) && hyphensIsConsonant(text.data[offset]) && hyphensIsVowel(text.data[offset + 1]);
        if (next < foundCount && found[next].offset == offset) {
            hyphensWrite(breaks, found[next].offset, found[next].kind);
            ++next;
        } else if (syllable) {
            hyphensWrite(breaks, (uint32_t)offset, HAYLEN_TEXT_LANGUAGE_SEGMENTER_BREAK_KIND_HYPHENATED);
        }
    }

    *result = true;
    return HAYLEN_RESULT_OK;
}

static HaylenResult hyphensStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenTextLanguageSegmenterTable table = {.segmentLines = hyphensSegmentLines};
    HyphensState* state = (HyphensState*)self;
    const HaylenObject segmenter = {&table, state};
    (void)kernel;
    return ((const HaylenTextLanguageSegmentersTable*)state->segmenters.table)->add(state->segmenters.self, segmenter, 0, &state->added, error);
}

static void hyphensStop(void* self) {
    HyphensState* state = (HyphensState*)self;
    if (state->added != 0) {
        ((const HaylenTextLanguageSegmentersTable*)state->segmenters.table)->remove(state->segmenters.self, state->added, NULL);
        state->added = 0;
    }
}

static void hyphensRelease(void* self) {
    hyphensStop(self);
    free(self);
}

HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_hyphens(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    HyphensState* state = (HyphensState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->requirements[0].service = hyphensText(HAYLEN_TEXT_LANGUAGE_SEGMENTERS_SERVICE);
    state->requirements[0].resolved = &state->segmenters;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = hyphensText("c-hyphens");
    definition->name = hyphensText("Hyphens of C");
    definition->version = hyphensText("1.0.0");
    definition->requirements = state->requirements;
    definition->requirementCount = 1;
    definition->self = state;
    definition->start = hyphensStart;
    definition->stop = hyphensStop;
    definition->release = hyphensRelease;
    return HAYLEN_RESULT_OK;
}
