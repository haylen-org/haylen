#include "CounterPlugin.h"

#include <string.h>

#include "haylen/contract/c/HaylenCore.h"

// What the plugin keeps while the process lives, which its definition points to: the services it requires, the category of its memory and its counts.
typedef struct CounterState {
    HaylenObject log;
    HaylenObject memory;
    HaylenName category;
    uint32_t updates;
    uint32_t starts;
} CounterState;

// The bytes that the plugin counts as its own while it runs.
enum { COUNTER_BYTES = 64 };

static HaylenString counterText(const char* text) {
    const HaylenString value = {text, strlen(text)};
    return value;
}

static uint32_t counterGetUpdates(void* self) {
    const CounterState* state = (const CounterState*)self;
    return state->updates;
}

static uint32_t counterGetStarts(void* self) {
    const CounterState* state = (const CounterState*)self;
    return state->starts;
}

static void counterWriteLog(const CounterState* state, const char* message) {
    const HaylenCoreLogTable* log = (const HaylenCoreLogTable*)state->log.table;
    HaylenCoreLogRecord record;
    memset(&record, 0, sizeof record);
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = HAYLEN_CORE_LOG_LEVEL_INFO;
    record.message = counterText(message);
    log->write(state->log.self, &record);
}

static HaylenResult counterStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    CounterState* state = (CounterState*)self;
    const HaylenCoreMemoryTable* memory = (const HaylenCoreMemoryTable*)state->memory.table;
    (void)error;
    state->category = kernel->intern(kernel->self, counterText("test.counter"));
    memory->track(state->memory.self, state->category, COUNTER_BYTES);
    ++state->starts;
    counterWriteLog(state, "The counter of C started.");
    return HAYLEN_RESULT_OK;
}

static void counterStop(void* self) {
    const CounterState* state = (const CounterState*)self;
    const HaylenCoreMemoryTable* memory = (const HaylenCoreMemoryTable*)state->memory.table;
    memory->track(state->memory.self, state->category, -COUNTER_BYTES);
    counterWriteLog(state, "The counter of C stopped.");
}

static HaylenResult counterUpdate(void* self, const HaylenStageContext* context, HaylenError* error) {
    CounterState* state = (CounterState*)self;
    if (context->header.type != HAYLEN_STAGE_CONTEXT_TYPE) {
        error->write(error->user, counterText("The counter of C received a context of another type."), counterText(""));
        return HAYLEN_RESULT_INVALID;
    }

    ++state->updates;
    return HAYLEN_RESULT_OK;
}

// The definition and everything it points to live in static storage, so they stay valid while the plugin is loaded.
HaylenResult haylen_plugin_c_counter(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static CounterState state;
    static const TestCounterTable table = {counterGetUpdates, counterGetStarts};
    static HaylenServiceProvision provisions[1];
    static HaylenServiceRequirement requirements[2];
    static HaylenStageHook stages[1];
    (void)kernel;

    memset(provisions, 0, sizeof provisions);
    provisions[0].service = counterText(TEST_COUNTER_SERVICE);
    provisions[0].object.table = &table;
    provisions[0].object.self = &state;

    memset(requirements, 0, sizeof requirements);
    requirements[0].service = counterText(HAYLEN_CORE_LOG_SERVICE);
    requirements[0].resolved = &state.log;
    requirements[1].service = counterText(HAYLEN_CORE_MEMORY_SERVICE);
    requirements[1].resolved = &state.memory;

    memset(stages, 0, sizeof stages);
    stages[0].stage = counterText("haylen.stage.update");
    stages[0].run = counterUpdate;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = counterText("c-counter");
    definition->name = counterText("Counter of C");
    definition->version = counterText("1.0.0");
    definition->provisions = provisions;
    definition->provisionCount = 1;
    definition->requirements = requirements;
    definition->requirementCount = 2;
    definition->stages = stages;
    definition->stageCount = 1;
    definition->self = &state;
    definition->start = counterStart;
    definition->stop = counterStop;
    return HAYLEN_RESULT_OK;
}
