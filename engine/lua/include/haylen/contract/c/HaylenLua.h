// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `ac6f1501772e24b8dd14e5a12132c98070bbd5b7bb96c934af44d8080559d6b8`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The Lua layer, which the plugin `haylen.lua` provides in an app that runs Lua: the modules that scripts require, from the Lua source of a plugin or from objects of registered types, which the Lua modules of plugins of every language reach through one registry.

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

// The qualified name by which plugins provide and require the service whose table is `HaylenLuaModulesTable`.
static const char HAYLEN_LUA_MODULES_SERVICE[] = "haylen.lua.Modules";

// The Lua modules that scripts require by name besides the modules of the engine, such as `maps` of a plugin: a module of Lua source runs the first time a script requires it, and a module of objects is a table of named objects of registered types, whose properties and methods scripts reach with no binding of their own.
typedef struct HaylenLuaModulesTable {
    // Adds a module under its name, which `require` takes, under an owner whose end removes it, so a later `require` of the name fails while a script keeps what it already required.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a module.
    HaylenResult (*remove)(void* self, HaylenHandle module, HaylenError* error);
} HaylenLuaModulesTable;

#ifdef __cplusplus
}
#endif
