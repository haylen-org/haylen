// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `1bd60cd027ad815b6457e071ad757de395bc9f380bf85ba07479c34cc5ddf5a7`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The Lua layer, which the plugin `haylen.lua` provides in an app that runs Lua: the modules that scripts require, from the Lua source of a plugin or from objects of registered types, and the services that plugins publish for scripts, which every Lua module of the engine and of plugins reaches through the same registries.

// A named object of a module of objects.
typedef struct HaylenLuaModuleField {
    HaylenStruct header;
    HaylenString name;
    HaylenInstance object;
} HaylenLuaModuleField;

// The id of the type of `HaylenLuaModuleField`, the hash of `haylen.lua.Module.Field`.
static const uint64_t HAYLEN_LUA_MODULE_FIELD_TYPE = 0xF2AE9AD63A10D810ULL;

// A Lua module of a plugin, which the Lua layer builds the first time a script requires it.
typedef struct HaylenLuaModuleTable {
    // Returns the Lua source of the module, which returns the value of the module as a file of `source/` does, or an empty text for a module of objects.
    HaylenString (*getSource)(void* self);
    // Returns the number of the objects of a module of objects.
    uint32_t (*getFieldCount)(void* self);
    // Returns an object of a module of objects by its place.
    HaylenResult (*getField)(void* self, uint32_t index, HaylenLuaModuleField* result, HaylenError* error);
} HaylenLuaModuleTable;

// A service that a plugin publishes for scripts.
typedef struct HaylenLuaServiceTable {
    // Returns the object that scripts reach, of a registered type whose accessors tell when it stops being usable.
    HaylenInstance (*getInstance)(void* self);
} HaylenLuaServiceTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenLuaModulesTable`.
static const char HAYLEN_LUA_MODULES_SERVICE[] = "haylen.lua.Modules";

// The Lua modules that scripts require by name besides the modules of the engine, such as `maps` of a plugin: a module of Lua source runs the first time a script requires it, and a module of objects is a table of named objects of registered types, whose properties and methods scripts reach with no binding of their own.
typedef struct HaylenLuaModulesTable {
    // Adds a module under its name, which `require` takes, under an owner whose end removes it, so a later `require` of the name fails while a script keeps what it already required.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a module.
    HaylenResult (*remove)(void* self, HaylenHandle module, HaylenError* error);
} HaylenLuaModulesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenLuaServicesTable`.
static const char HAYLEN_LUA_SERVICES_SERVICE[] = "haylen.lua.Services";

// The services that plugins publish for scripts by name, which `haylen.plugins.service` returns: an object of a registered type that a native plugin publishes, or the table that a Lua plugin provides. A name that several plugins publish answers with the one published last, so a plugin replaces what scripts reach under a name.
typedef struct HaylenLuaServicesTable {
    // Publishes a service for scripts under a name, under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject service, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a service, so its name answers with the one published before it, if any.
    HaylenResult (*remove)(void* self, HaylenHandle service, HaylenError* error);
} HaylenLuaServicesTable;

#ifdef __cplusplus
}
#endif
