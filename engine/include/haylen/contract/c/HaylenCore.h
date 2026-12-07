// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `4a3cbd8fc95ef70a9f15da3969381c51b9571d78d4f4535d4188bfdb40142634`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The services of the kernel, which every plugin reaches and none removes: the plugin set, the log, the accounting of memory and the process.

// Whether a plugin starts with each engine or once for the process.
enum HaylenCorePluginsScope { HAYLEN_CORE_PLUGINS_SCOPE_ENGINE = 0, HAYLEN_CORE_PLUGINS_SCOPE_PROCESS = 1 };

// What the plugin set knows of a plugin, whose texts stay valid while the plugin is loaded.
typedef struct HaylenCorePluginsInfo {
    HaylenStruct header;
    HaylenString id;
    HaylenString name;
    HaylenString version;
    uint32_t scope;
    bool started;
} HaylenCorePluginsInfo;

// The id of the type of `HaylenCorePluginsInfo`, the hash of `haylen.core.Plugins.Info`.
static const uint64_t HAYLEN_CORE_PLUGINS_INFO_TYPE = 0x7175892B14356917ULL;

// How serious a record is.
enum HaylenCoreLogLevel { HAYLEN_CORE_LOG_LEVEL_DEBUG = 0, HAYLEN_CORE_LOG_LEVEL_INFO = 1, HAYLEN_CORE_LOG_LEVEL_WARNING = 2, HAYLEN_CORE_LOG_LEVEL_ERROR = 3 };

// One record of the log.
typedef struct HaylenCoreLogRecord {
    HaylenStruct header;
    uint32_t level;
    HaylenString message;
} HaylenCoreLogRecord;

// The id of the type of `HaylenCoreLogRecord`, the hash of `haylen.core.Log.Record`.
static const uint64_t HAYLEN_CORE_LOG_RECORD_TYPE = 0xF5476F33AC7C9F28ULL;

// The memory of one category.
typedef struct HaylenCoreMemoryUsage {
    HaylenStruct header;
    int64_t bytes;
    int64_t peak;
} HaylenCoreMemoryUsage;

// The id of the type of `HaylenCoreMemoryUsage`, the hash of `haylen.core.Memory.Usage`.
static const uint64_t HAYLEN_CORE_MEMORY_USAGE_TYPE = 0x67FD1D12DDCB7D03ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenCorePluginsTable`.
static const char HAYLEN_CORE_PLUGINS_SERVICE[] = "haylen.core.Plugins";

// The plugins of the plugin set of the process and of the engine, in the order they start.
typedef struct HaylenCorePluginsTable {
    // Returns the number of plugins of the set.
    uint32_t (*getCount)(void* self);
    // Describes the plugin at a place of the start order.
    HaylenResult (*describe)(void* self, uint32_t index, HaylenCorePluginsInfo* result, HaylenError* error);
} HaylenCorePluginsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreLogTable`.
static const char HAYLEN_CORE_LOG_SERVICE[] = "haylen.core.Log";

// The log of the engine, which writes every record to the log of the platform and the recent log of the debug tools.
typedef struct HaylenCoreLogTable {
    // Writes a record.
    void (*write)(void* self, const HaylenCoreLogRecord* record);
} HaylenCoreLogTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreMemoryTable`.
static const char HAYLEN_CORE_MEMORY_SERVICE[] = "haylen.core.Memory";

// The accounting of the memory that plugins allocate themselves, which the memory budget and the statistics of the engine count.
typedef struct HaylenCoreMemoryTable {
    // Counts bytes that a plugin allocated, or released with a negative count, under a category, such as `maps.tiles`.
    void (*track)(void* self, HaylenName category, int64_t bytes);
    // Returns the memory of a category.
    HaylenResult (*getUsage)(void* self, HaylenName category, HaylenCoreMemoryUsage* result, HaylenError* error);
} HaylenCoreMemoryTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenCoreProcessTable`.
static const char HAYLEN_CORE_PROCESS_SERVICE[] = "haylen.core.Process";

// The process that plays the apps, which outlives every engine that it makes.
typedef struct HaylenCoreProcessTable {
    // Ends the process before its first engine starts, with the exit status and the reason that the log keeps, such as a store client that starts the app again through itself. Only the start of a plugin of the process and the hooks of the launch phases end the process, which ends once the hook that asked returns.
    HaylenResult (*exit)(void* self, int32_t status, HaylenString reason, HaylenError* error);
} HaylenCoreProcessTable;

#ifdef __cplusplus
}
#endif
