#include "TinyLanguage.h"

#include <string.h>

#include "haylen/contract/c/HaylenCore.h"

// What the runtime keeps while the process lives, which its definition points to: the services it requires, the owner of its kind and its counts.
typedef struct TinyState {
    HaylenObject log;
    HaylenObject lifetimes;
    HaylenObject applications;
    HaylenOwner owner;
    uint32_t starts;
    uint32_t stops;
    uint32_t lines;
} TinyState;

static HaylenString tinyText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static uint32_t tinyGetStarts(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->starts;
}

static uint32_t tinyGetStops(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->stops;
}

static uint32_t tinyGetLines(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->lines;
}

static void tinyLog(const TinyState* state, HaylenString message) {
    const HaylenCoreLogTable* log = (const HaylenCoreLogTable*)state->log.table;
    HaylenCoreLogRecord record;
    memset(&record, 0, sizeof record);
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = HAYLEN_CORE_LOG_LEVEL_INFO;
    record.message = message;
    log->write(state->log.self, &record, NULL);
}

// Runs one statement of a line, which is `log` or `fail` followed by a space and its text.
static HaylenResult tinyRun(TinyState* state, const char* line, size_t length, HaylenError* error) {
    static const char logWord[] = "log ";
    static const char failWord[] = "fail ";
    const size_t logLength = sizeof logWord - 1;
    const size_t failLength = sizeof failWord - 1;
    HaylenString text;

    if (length >= logLength && memcmp(line, logWord, logLength) == 0) {
        text.data = line + logLength;
        text.size = length - logLength;
        tinyLog(state, text);
        ++state->lines;
        return HAYLEN_RESULT_OK;
    }

    if (length >= failLength && memcmp(line, failWord, failLength) == 0) {
        text.data = line + failLength;
        text.size = length - failLength;
        error->write(error->user, text, tinyText(""));
        return HAYLEN_RESULT_FAILED;
    }

    error->write(error->user, tinyText("A line of a tiny app starts with \"log\" or \"fail\"."), tinyText(""));
    return HAYLEN_RESULT_FAILED;
}

// Runs the entry of an app line by line, leaving out empty lines.
static HaylenResult tinyStart(void* self, HaylenBytes entry, HaylenError* error) {
    TinyState* state = (TinyState*)self;
    const char* text = (const char*)entry.data;
    size_t begin = 0;
    ++state->starts;

    while (begin < entry.size) {
        size_t end = begin;
        HaylenResult result = HAYLEN_RESULT_OK;
        while (end < entry.size && text[end] != '\n') {
            ++end;
        }

        if (end > begin) {
            result = tinyRun(state, text + begin, end - begin, error);
        }

        if (result != HAYLEN_RESULT_OK) {
            return result;
        }

        begin = end + 1;
    }

    return HAYLEN_RESULT_OK;
}

static void tinyStop(void* self) {
    TinyState* state = (TinyState*)self;
    ++state->stops;
}

// Adds the kind `tiny` under an owner of the runtime, which ends when the process stops the runtime, and counts from zero in every process.
static HaylenResult tinyStartProcess(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenCoreApplicationTable applicationTable = {tinyStart, tinyStop};
    TinyState* state = (TinyState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenCoreApplicationsTable* applications = (const HaylenCoreApplicationsTable*)state->applications.table;
    HaylenCoreLifetimesOptions owner;
    HaylenCoreApplicationsDescription description;
    HaylenObject application;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    state->starts = 0;
    state->stops = 0;
    state->lines = 0;
    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&description, 0, sizeof description);
    description.header.type = HAYLEN_CORE_APPLICATIONS_DESCRIPTION_TYPE;
    description.kind = tinyText("tiny");
    description.entry = tinyText("source/tiny/main.tiny");
    application.table = &applicationTable;
    application.self = state;
    return applications->add(state->applications.self, &description, application, state->owner, &added, error);
}

static void tinyStopProcess(void* self) {
    const TinyState* state = (const TinyState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

// The definition and everything it points to live in static storage, so they stay valid while the plugin is loaded.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tiny(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static TinyState state;
    static const TestTinyTable table = {tinyGetStarts, tinyGetStops, tinyGetLines};
    static HaylenServiceProvision provisions[1];
    static HaylenServiceRequirement requirements[3];
    (void)kernel;

    memset(provisions, 0, sizeof provisions);
    provisions[0].service = tinyText(TEST_TINY_SERVICE);
    provisions[0].object.table = &table;
    provisions[0].object.self = &state;

    memset(requirements, 0, sizeof requirements);
    requirements[0].service = tinyText(HAYLEN_CORE_LOG_SERVICE);
    requirements[0].resolved = &state.log;
    requirements[1].service = tinyText(HAYLEN_CORE_LIFETIMES_SERVICE);
    requirements[1].resolved = &state.lifetimes;
    requirements[2].service = tinyText(HAYLEN_CORE_APPLICATIONS_SERVICE);
    requirements[2].resolved = &state.applications;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = tinyText("c-tiny");
    definition->name = tinyText("Tiny language of C");
    definition->version = tinyText("1.0.0");
    definition->provisions = provisions;
    definition->provisionCount = 1;
    definition->requirements = requirements;
    definition->requirementCount = 3;
    definition->self = &state;
    definition->startProcess = tinyStartProcess;
    definition->stopProcess = tinyStopProcess;
    return HAYLEN_RESULT_OK;
}
