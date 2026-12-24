#include "CounterPlugin.h"

#include <stdlib.h>
#include <string.h>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

// What the plugin keeps for one engine, which its definition points to: the services that it provides and requires, its hook, the category of its memory, its counts, its types, its owner and its gauge.
typedef struct CounterState {
    HaylenServiceProvision provisions[1];
    HaylenServiceRequirement requirements[5];
    HaylenStageHook stages[1];
    HaylenObject log;
    HaylenObject memory;
    HaylenObject lifetimes;
    HaylenObject types;
    HaylenObject events;
    HaylenName category;
    uint32_t updates;
    uint32_t starts;
    uint32_t heard;
    int64_t lastCount;
    uint32_t releases;
    uint32_t tickedType;
    uint32_t countProperty;
    HaylenOwner owner;
    TestCounterGauge gauge;
    int64_t ticked;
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

static uint32_t counterGetHeard(void* self) {
    const CounterState* state = (const CounterState*)self;
    return state->heard;
}

static int64_t counterGetLastCount(void* self) {
    const CounterState* state = (const CounterState*)self;
    return state->lastCount;
}

static uint32_t counterGetReleases(void* self) {
    const CounterState* state = (const CounterState*)self;
    return state->releases;
}

static TestCounterGauge* counterGetGauge(void* self) {
    CounterState* state = (CounterState*)self;
    return &state->gauge;
}

static void counterWriteLog(const CounterState* state, const char* message) {
    const HaylenCoreLogTable* log = (const HaylenCoreLogTable*)state->log.table;
    HaylenCoreLogRecord record;
    memset(&record, 0, sizeof record);
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = HAYLEN_CORE_LOG_LEVEL_INFO;
    record.message = counterText(message);
    log->write(state->log.self, &record, NULL);
}

// The accessors of the gauge, which the engine calls with the gauge in `target`.
static HaylenResult gaugeRead(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error) {
    const TestCounterGauge* gauge = (const TestCounterGauge*)target.pointer;
    (void)self;
    (void)property;
    (void)error;
    memset(result, 0, sizeof *result);
    result->kind = HAYLEN_VARIANT_NUMBER;
    result->value.number = gauge->level;
    return HAYLEN_RESULT_OK;
}

static HaylenResult gaugeWrite(void* self, HaylenInstance target, uint32_t property, HaylenVariant value, HaylenError* error) {
    TestCounterGauge* gauge = (TestCounterGauge*)target.pointer;
    (void)self;
    (void)property;
    if (value.kind != HAYLEN_VARIANT_NUMBER) {
        error->write(error->user, counterText("The level of a gauge is a number."), counterText(""));
        return HAYLEN_RESULT_INVALID;
    }

    gauge->level = value.value.number;
    return HAYLEN_RESULT_OK;
}

static HaylenResult gaugeInvoke(void* self, HaylenInstance target, uint32_t method, const HaylenVariant* arguments, size_t argumentsCount, HaylenVariant* result, HaylenError* error) {
    TestCounterGauge* gauge = (TestCounterGauge*)target.pointer;
    (void)self;
    (void)method;
    (void)arguments;
    (void)argumentsCount;
    (void)error;
    gauge->level = 0.0;
    memset(result, 0, sizeof *result);
    return HAYLEN_RESULT_OK;
}

static bool gaugeIsValid(void* self, HaylenInstance target) {
    const TestCounterGauge* gauge = (const TestCounterGauge*)target.pointer;
    (void)self;
    return !gauge->retired;
}

// The accessors of an event `c-counter.Ticked`, whose value is the count it carries.
static HaylenResult tickedRead(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error) {
    const int64_t* count = (const int64_t*)target.pointer;
    (void)self;
    (void)property;
    (void)error;
    memset(result, 0, sizeof *result);
    result->kind = HAYLEN_VARIANT_INTEGER;
    result->value.integer = *count;
    return HAYLEN_RESULT_OK;
}

static bool tickedIsValid(void* self, HaylenInstance target) {
    (void)self;
    (void)target;
    return true;
}

// The listener of the plugin reads the count of each event through the type registry, as it would read an event of another plugin or of the engine.
static HaylenResult counterHear(void* user, const HaylenStruct* arguments, HaylenError* error) {
    CounterState* state = (CounterState*)user;
    const HaylenCoreEventsDelivery* delivery = (const HaylenCoreEventsDelivery*)arguments;
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    HaylenVariant count;
    const HaylenResult result = types->read(state->types.self, delivery->event, state->countProperty, &count, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->lastCount = count.value.integer;
    ++state->heard;
    return HAYLEN_RESULT_OK;
}

static void counterReleaseListener(void* user) {
    CounterState* state = (CounterState*)user;
    ++state->releases;
}

// Registers the gauge and the event of the plugin in the engine that starts, and listens to its own event under an owner that ends when the plugin stops.
static HaylenResult counterRegister(CounterState* state, HaylenError* error) {
    static const HaylenCoreTypeAccessorsTable gaugeAccessors = {gaugeRead, gaugeWrite, gaugeInvoke, gaugeIsValid};
    static const HaylenCoreTypeAccessorsTable tickedAccessors = {tickedRead, NULL, NULL, tickedIsValid};
    static const uint32_t gaugeMarks[2] = {HAYLEN_CORE_TYPES_MARK_ANIMATE, HAYLEN_CORE_TYPES_MARK_INSPECT};
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    const HaylenCoreTypesTable* types = (const HaylenCoreTypesTable*)state->types.table;
    const HaylenCoreEventsTable* events = (const HaylenCoreEventsTable*)state->events.table;
    HaylenCoreTypesProperty level;
    HaylenCoreTypesMethod reset;
    HaylenCoreTypesDefinition gauge;
    HaylenCoreTypesProperty count;
    HaylenCoreTypesDefinition ticked;
    HaylenCoreLifetimesOptions owner;
    HaylenCoreEventsListenOptions listen;
    HaylenCallback hear;
    const HaylenObject gaugeObject = {&gaugeAccessors, NULL};
    const HaylenObject tickedObject = {&tickedAccessors, NULL};
    uint32_t gaugeType = 0;
    HaylenResult result = HAYLEN_RESULT_OK;

    memset(&level, 0, sizeof level);
    level.header.type = HAYLEN_CORE_TYPES_PROPERTY_TYPE;
    level.name = counterText("level");
    level.kind = HAYLEN_CORE_TYPES_KIND_NUMBER;
    level.access = HAYLEN_CORE_TYPES_ACCESS_READ_WRITE;
    level.marks = gaugeMarks;
    level.marksCount = 2;
    level.unit = counterText("");
    level.range.header.type = HAYLEN_CORE_TYPES_RANGE_TYPE;
    level.range.maximum = 10.0;
    level.defaultValue.kind = HAYLEN_VARIANT_NUMBER;
    level.defaultValue.value.number = 1.0;
    level.group = counterText("Gauge");
    level.hint = counterText("How full the gauge is.");
    memset(&reset, 0, sizeof reset);
    reset.header.type = HAYLEN_CORE_TYPES_METHOD_TYPE;
    reset.name = counterText("reset");
    memset(&gauge, 0, sizeof gauge);
    gauge.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
    gauge.name = counterText("c-counter.Gauge");
    gauge.category = HAYLEN_CORE_TYPES_CATEGORY_OBJECT;
    gauge.properties = &level;
    gauge.propertiesCount = 1;
    gauge.methods = &reset;
    gauge.methodsCount = 1;
    result = types->add(state->types.self, &gauge, gaugeObject, &gaugeType, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&count, 0, sizeof count);
    count.header.type = HAYLEN_CORE_TYPES_PROPERTY_TYPE;
    count.name = counterText("count");
    count.kind = HAYLEN_CORE_TYPES_KIND_INTEGER;
    count.access = HAYLEN_CORE_TYPES_ACCESS_READ_ONLY;
    count.unit = counterText("");
    count.range.header.type = HAYLEN_CORE_TYPES_RANGE_TYPE;
    memset(&ticked, 0, sizeof ticked);
    ticked.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
    ticked.name = counterText("c-counter.Ticked");
    ticked.category = HAYLEN_CORE_TYPES_CATEGORY_EVENT;
    ticked.properties = &count;
    ticked.propertiesCount = 1;
    result = types->add(state->types.self, &ticked, tickedObject, &state->tickedType, error);
    if (result == HAYLEN_RESULT_OK) {
        result = types->findProperty(state->types.self, state->tickedType, counterText("count"), &state->countProperty, error);
    }

    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&owner, 0, sizeof owner);
    owner.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    result = lifetimes->create(state->lifetimes.self, &owner, &state->owner, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&listen, 0, sizeof listen);
    listen.header.type = HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE;
    listen.owner = state->owner;
    listen.channel = counterText("");
    hear.invoke = counterHear;
    hear.user = state;
    hear.release = counterReleaseListener;
    return events->listen(state->events.self, state->tickedType, hear, &listen, error);
}

static HaylenResult counterStart(void* self, const HaylenKernel* kernel, HaylenError* error) {
    CounterState* state = (CounterState*)self;
    const HaylenCoreMemoryTable* memory = (const HaylenCoreMemoryTable*)state->memory.table;
    state->category = kernel->intern(kernel->self, counterText("test.counter"));
    memory->track(state->memory.self, state->category, COUNTER_BYTES);
    ++state->starts;
    state->gauge.level = 1.0;
    state->gauge.retired = false;
    counterWriteLog(state, "The counter of C started.");
    return counterRegister(state, error);
}

static void counterStop(void* self) {
    const CounterState* state = (const CounterState*)self;
    const HaylenCoreMemoryTable* memory = (const HaylenCoreMemoryTable*)state->memory.table;
    const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
    lifetimes->end(state->lifetimes.self, state->owner);
    memory->track(state->memory.self, state->category, -COUNTER_BYTES);
    counterWriteLog(state, "The counter of C stopped.");
}

// Every update publishes the event `c-counter.Ticked` with the count of updates.
static HaylenResult counterUpdate(void* self, const HaylenStageContext* context, HaylenError* error) {
    CounterState* state = (CounterState*)self;
    const HaylenCoreEventsTable* events = (const HaylenCoreEventsTable*)state->events.table;
    HaylenInstance event;
    bool consumed = false;
    if (context->header.type != HAYLEN_STAGE_CONTEXT_TYPE) {
        error->write(error->user, counterText("The counter of C received a context of another type."), counterText(""));
        return HAYLEN_RESULT_INVALID;
    }

    ++state->updates;
    state->ticked = state->updates;
    event.type = state->tickedType;
    event.pointer = &state->ticked;
    return events->emit(state->events.self, event, counterText(""), &consumed, error);
}

// Ends the owner that a failed start left, and frees the state.
static void counterRelease(void* self) {
    CounterState* state = (CounterState*)self;
    if (state->owner != 0) {
        const HaylenCoreLifetimesTable* lifetimes = (const HaylenCoreLifetimesTable*)state->lifetimes.table;
        lifetimes->end(state->lifetimes.self, state->owner);
    }

    free(state);
}

// The state of each definition holds everything that the definition points to, which `counterRelease` frees.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_counter(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static const TestCounterTable table = {counterGetUpdates, counterGetStarts, counterGetHeard, counterGetLastCount, counterGetReleases, counterGetGauge};
    CounterState* state = (CounterState*)calloc(1, sizeof *state);
    (void)kernel;
    if (state == NULL) {
        return HAYLEN_RESULT_OUT_OF_MEMORY;
    }

    state->provisions[0].service = counterText(TEST_COUNTER_SERVICE);
    state->provisions[0].object.table = &table;
    state->provisions[0].object.self = state;

    state->requirements[0].service = counterText(HAYLEN_CORE_LOG_SERVICE);
    state->requirements[0].resolved = &state->log;
    state->requirements[1].service = counterText(HAYLEN_CORE_MEMORY_SERVICE);
    state->requirements[1].resolved = &state->memory;
    state->requirements[2].service = counterText(HAYLEN_CORE_LIFETIMES_SERVICE);
    state->requirements[2].resolved = &state->lifetimes;
    state->requirements[3].service = counterText(HAYLEN_CORE_TYPES_SERVICE);
    state->requirements[3].resolved = &state->types;
    state->requirements[4].service = counterText(HAYLEN_CORE_EVENTS_SERVICE);
    state->requirements[4].resolved = &state->events;

    state->stages[0].stage = counterText(HAYLEN_STAGE_UPDATE);
    state->stages[0].run = counterUpdate;

    memset(definition, 0, sizeof *definition);
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = counterText("c-counter");
    definition->name = counterText("Counter of C");
    definition->version = counterText("1.0.0");
    definition->provisions = state->provisions;
    definition->provisionCount = 1;
    definition->requirements = state->requirements;
    definition->requirementCount = 5;
    definition->stages = state->stages;
    definition->stageCount = 1;
    definition->self = state;
    definition->start = counterStart;
    definition->stop = counterStop;
    definition->release = counterRelease;
    return HAYLEN_RESULT_OK;
}
