#include "TinyLanguage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"

// The most breakpoints that the debugger of the runtime keeps.
enum { TINY_MAX_BREAKPOINTS = 8 };

// What the runtime keeps while the process lives, which its definition points to: the services that it provides and requires, the owner of its kind, the debug channel of the engine of the app that plays, the breakpoints of the debugger and its counts.
typedef struct TinyState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[3];
    HaylenObject log;
    HaylenObject lifetimes;
    HaylenObject applications;
    HaylenObject channel;
    HaylenOwner owner;
    uint32_t breakpoints[TINY_MAX_BREAKPOINTS];
    uint32_t breakpointCount;
    int resumed;
    int halted;
    uint32_t starts;
    uint32_t compiledStarts;
    uint32_t stops;
    uint32_t lines;
    uint32_t reloads;
    uint32_t halts;
} TinyState;

static HaylenString tinyText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static HaylenString tinyEntry(void) {
    return tinyText("source/tiny/main.tiny");
}

static HaylenString tinyCompiledEntry(void) {
    return tinyText("source/tiny/main.tinyc");
}

static int tinyIsPath(HaylenString path, HaylenString expected) {
    return path.size == expected.size && memcmp(path.data, expected.data, path.size) == 0;
}

// Takes the header line that the compiler of the tiny language writes before the statements of a source, and fails for code without it, such as a file that was not compiled or that a newer compiler wrote.
static HaylenResult tinyTakeHeader(HaylenBytes* code, HaylenError* error) {
    static const char header[] = "tinyc 1\n";
    const size_t length = sizeof header - 1;
    if (code->size < length || memcmp(code->data, header, length) != 0) {
        error->write(error->user, tinyText("The compiled code of a tiny app starts with the line \"tinyc 1\". Compile its source again with the compiler of the tiny language."), tinyText(""));
        return HAYLEN_RESULT_FAILED;
    }

    code->data = (const uint8_t*)code->data + length;
    code->size -= length;
    return HAYLEN_RESULT_OK;
}

static uint32_t tinyGetStarts(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->starts;
}

static uint32_t tinyGetCompiledStarts(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->compiledStarts;
}

static uint32_t tinyGetStops(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->stops;
}

static uint32_t tinyGetLines(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->lines;
}

static uint32_t tinyGetReloads(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->reloads;
}

static uint32_t tinyGetHalts(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->halts;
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

// Writes the failure of a message that the debugger sends to the log, since no caller hears it.
static void tinyLogFailure(void* user, HaylenString message, HaylenString code) {
    (void)code;
    tinyLog((const TinyState*)user, message);
}

// Hands a message to the debugger client, while the app that plays has a debug channel.
static void tinySend(TinyState* state, const char* message) {
    const HaylenPlatformDebugChannelTable* channel = (const HaylenPlatformDebugChannelTable*)state->channel.table;
    HaylenError failure;
    if (channel == NULL) {
        return;
    }

    failure.user = state;
    failure.write = tinyLogFailure;
    (void)channel->send(state->channel.self, tinyText(message), &failure);
}

// Holds the app at the line of a breakpoint until the client lets it go on, or the channel ends the halt.
static HaylenResult tinyHalt(TinyState* state, uint32_t line, HaylenError* error) {
    const HaylenPlatformDebugChannelTable* channel = (const HaylenPlatformDebugChannelTable*)state->channel.table;
    char stopped[160];
    bool ending = false;
    HaylenResult result = HAYLEN_RESULT_OK;
    if (channel == NULL || !channel->canHalt(state->channel.self)) {
        return HAYLEN_RESULT_OK;
    }

    ++state->halts;
    state->halted = 1;
    state->resumed = 0;
    snprintf(stopped, sizeof stopped, "{\"type\":\"event\",\"event\":\"stopped\",\"body\":{\"reason\":\"breakpoint\",\"threadId\":1,\"line\":%u}}", (unsigned)line);
    tinySend(state, stopped);
    while (!state->resumed && !ending && result == HAYLEN_RESULT_OK) {
        result = channel->pumpHalted(state->channel.self, &ending, error);
    }

    state->halted = 0;
    return result;
}

static int tinyHasBreakpoint(const TinyState* state, uint32_t line) {
    for (uint32_t index = 0; index < state->breakpointCount; ++index) {
        if (state->breakpoints[index] == line) {
            return 1;
        }
    }

    return 0;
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

// Runs the entry of an app line by line, leaving out empty lines and halting at the lines of the breakpoints before they run.
static HaylenResult tinyRunEntry(TinyState* state, HaylenBytes entry, HaylenError* error) {
    const char* text = (const char*)entry.data;
    size_t begin = 0;
    uint32_t number = 1;

    while (begin < entry.size) {
        size_t end = begin;
        HaylenResult result = HAYLEN_RESULT_OK;
        while (end < entry.size && text[end] != '\n') {
            ++end;
        }

        if (end > begin && tinyHasBreakpoint(state, number)) {
            result = tinyHalt(state, number, error);
        }

        if (end > begin && result == HAYLEN_RESULT_OK) {
            result = tinyRun(state, text + begin, end - begin, error);
        }

        if (result != HAYLEN_RESULT_OK) {
            return result;
        }

        begin = end + 1;
        ++number;
    }

    return HAYLEN_RESULT_OK;
}

// The runtime keeps the debug channel of the engine until the app stops, and an engine without one runs the app without its debugger, which the log tells. The compiled code of an entry is its source after the header of the compiler, so its lines keep the numbers of the source.
static HaylenResult tinyStart(void* self, HaylenBytes entry, uint32_t form, const HaylenKernel* engine, HaylenError* error) {
    TinyState* state = (TinyState*)self;
    HaylenError missing;
    missing.user = state;
    missing.write = tinyLogFailure;
    ++state->starts;
    if (form == HAYLEN_CORE_APPLICATION_FORM_COMPILED) {
        ++state->compiledStarts;
        if (tinyTakeHeader(&entry, error) != HAYLEN_RESULT_OK) {
            return HAYLEN_RESULT_FAILED;
        }
    }

    if (engine->findService(engine->self, tinyText(HAYLEN_PLATFORM_DEBUG_CHANNEL_SERVICE), &state->channel, &missing) != HAYLEN_RESULT_OK) {
        memset(&state->channel, 0, sizeof state->channel);
    }

    return tinyRunEntry(state, entry, error);
}

// A saved entry or the code that its compiler wrote again runs again in place, and the language has no other files the app reads.
static HaylenResult tinyReload(void* self, HaylenString path, HaylenBytes source, uint32_t* change, HaylenError* error) {
    TinyState* state = (TinyState*)self;
    const int compiled = tinyIsPath(path, tinyCompiledEntry());
    if (!compiled && !tinyIsPath(path, tinyEntry())) {
        *change = HAYLEN_CORE_APPLICATION_CHANGE_NEXT_LOAD;
        return HAYLEN_RESULT_OK;
    }

    if (compiled && tinyTakeHeader(&source, error) != HAYLEN_RESULT_OK) {
        return HAYLEN_RESULT_FAILED;
    }

    ++state->reloads;
    *change = HAYLEN_CORE_APPLICATION_CHANGE_IN_PLACE;
    return tinyRunEntry(state, source, error);
}

// Reads the number after a key in the text of a message, or 0 when the key is missing.
static uint32_t tinyNumberAfter(const char* text, const char* key, const char** next) {
    const char* found = strstr(text, key);
    if (found == NULL) {
        *next = NULL;
        return 0;
    }

    found += strlen(key);
    *next = found;
    return (uint32_t)strtoul(found, NULL, 10);
}

// Keeps the lines of `setBreakpoints`, lets a halt go on `continue` and refuses every other request, which a test runtime needs no more than.
static HaylenResult tinyReceiveDebugMessage(void* self, HaylenString message, HaylenError* error) {
    TinyState* state = (TinyState*)self;
    char text[1024];
    char response[512];
    const char* next = NULL;
    (void)error;
    const size_t size = message.size < sizeof text - 1 ? message.size : sizeof text - 1;
    memcpy(text, message.data, size);
    text[size] = '\0';
    const uint32_t sequence = tinyNumberAfter(text, "\"seq\":", &next);

    if (strstr(text, "\"command\":\"setBreakpoints\"") != NULL) {
        int written = snprintf(response, sizeof response, "{\"type\":\"response\",\"request_seq\":%u,\"command\":\"setBreakpoints\",\"success\":true,\"body\":{\"breakpoints\":[", (unsigned)sequence);
        const char* cursor = text;
        state->breakpointCount = 0;
        while (state->breakpointCount < TINY_MAX_BREAKPOINTS) {
            const uint32_t line = tinyNumberAfter(cursor, "\"line\":", &next);
            if (next == NULL) {
                break;
            }

            state->breakpoints[state->breakpointCount] = line;
            written += snprintf(response + written, sizeof response - (size_t)written, "%s{\"verified\":true,\"line\":%u}", state->breakpointCount == 0 ? "" : ",", (unsigned)line);
            ++state->breakpointCount;
            cursor = next;
        }

        snprintf(response + written, sizeof response - (size_t)written, "]}}");
        tinySend(state, response);
        return HAYLEN_RESULT_OK;
    }

    if (strstr(text, "\"command\":\"continue\"") != NULL) {
        state->resumed = 1;
        snprintf(response, sizeof response, "{\"type\":\"response\",\"request_seq\":%u,\"command\":\"continue\",\"success\":true}", (unsigned)sequence);
        tinySend(state, response);
        return HAYLEN_RESULT_OK;
    }

    snprintf(response, sizeof response, "{\"type\":\"response\",\"request_seq\":%u,\"success\":false,\"message\":\"The tiny language answers only setBreakpoints and continue.\"}", (unsigned)sequence);
    tinySend(state, response);
    return HAYLEN_RESULT_OK;
}

static void tinyDisconnectDebugger(void* self) {
    TinyState* state = (TinyState*)self;
    state->breakpointCount = 0;
    state->resumed = 1;
}

static bool tinyIsHalted(void* self) {
    const TinyState* state = (const TinyState*)self;
    return state->halted != 0;
}

static void tinyStop(void* self) {
    TinyState* state = (TinyState*)self;
    memset(&state->channel, 0, sizeof state->channel);
    ++state->stops;
}

// Adds the kind `tiny` under an owner of the runtime, which ends when the process stops the runtime.
static HaylenResult tinyStartProcess(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static const HaylenCoreApplicationTable applicationTable = {tinyStart, tinyReload, tinyReceiveDebugMessage, tinyDisconnectDebugger, tinyIsHalted, tinyStop};
    TinyState* state = (TinyState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenCoreApplicationsTable* applications = (const HaylenCoreApplicationsTable*)state->applications.table;
    HaylenCoreLifetimesOptions owner;
    HaylenCoreApplicationsDescription description;
    HaylenObject application;
    HaylenHandle added = 0;
    HaylenResult result = HAYLEN_RESULT_OK;
    (void)kernel;

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&description, 0, sizeof description);
    description.header.type = HAYLEN_CORE_APPLICATIONS_DESCRIPTION_TYPE;
    description.kind = tinyText("tiny");
    description.entry = tinyEntry();
    description.code = tinyText(".tinyc");
    application.table = &applicationTable;
    application.self = state;
    return applications->add(state->applications.self, &description, application, state->owner, &added, error);
}

static void tinyStopProcess(void* self) {
    const TinyState* state = (const TinyState*)self;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
}

// Ends the owner that a failed start left, and frees the state.
static void tinyRelease(void* self) {
    TinyState* state = (TinyState*)self;
    if (state->owner != 0) {
        const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
        lifetimes->end(state->lifetimes.self, state->owner);
    }

    free(state);
}

// The state of each definition holds everything that the definition points to, which `tinyRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_tiny(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestTinyTable table = {tinyGetStarts, tinyGetCompiledStarts, tinyGetStops, tinyGetLines, tinyGetReloads, tinyGetHalts};
    TinyState* state = (TinyState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = tinyText(TEST_TINY_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = tinyText(HAYLEN_CORE_LOG_SERVICE);
    state->requirements[0].resolved = &state->log;
    state->requirements[1].service = tinyText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[1].resolved = &state->lifetimes;
    state->requirements[2].service = tinyText(HAYLEN_CORE_APPLICATIONS_SERVICE);
    state->requirements[2].resolved = &state->applications;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = tinyText("c-tiny");
    definition->name = tinyText("Tiny language of C");
    definition->version = tinyText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 3;
    definition->self = state;
    definition->startProcess = tinyStartProcess;
    definition->stopProcess = tinyStopProcess;
    definition->release = tinyRelease;
    return HAYLEN_RESULT_OK;
}
