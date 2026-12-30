// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `2c501e0955ae27f813e34f26298c780cda50e7ba1a3b077c784a371f66ee3beb`.
#pragma once

#include "haylen/contract/HaylenContract.h"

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

// A searcher of Lua modules of a plugin, which the Lua layer asks for a name that no other module takes.
typedef struct HaylenLuaSearcherTable {
    // Returns the Lua source of the module of a name, which returns the value of the module as a file of `source/` does, or an empty text when the searcher has no module of the name.
    HaylenString (*find)(void* self, HaylenString name);
} HaylenLuaSearcherTable;

// An autoload of a plugin.
typedef struct HaylenLuaAutoloadTable {
    // Returns the name of the Lua module of the autoload, which `require` loads and which returns the table of the autoload, such as `analytics` of a plugin.
    HaylenString (*getModule)(void* self);
} HaylenLuaAutoloadTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenLuaModulesTable`.
static const char HAYLEN_LUA_MODULES_SERVICE[] = "haylen.lua.Modules";

// The Lua modules that scripts require by name besides the modules of the engine, such as `maps` of a plugin: a module of Lua source runs the first time a script requires it, and a module of objects is a table of named objects of registered types, whose properties and methods scripts reach with no binding of their own.
typedef struct HaylenLuaModulesTable {
    // Adds a module under its name, which `require` takes, under an owner whose end removes it, so a later `require` of the name fails while a script keeps what it already required.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Adds a module that takes the place of the module of the engine of the same name, such as `haylen.ui`, or of a plugin of the engine that the app leaves out, such as `haylen.graphics3d` of an app that removes the 3D renderer, under an owner whose end gives the name back. A script that required the module before keeps it, and the next `require` gets the module of the plugin. Several plugins replace one module, each in front of the ones that replaced it before. The source of the module receives the name and, as its second argument, a function without arguments that returns the module that it stands in front of, built at its first call.
    HaylenResult (*replace)(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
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

// The qualified name by which plugins provide and require the service whose table is `HaylenLuaSearchersTable`.
static const char HAYLEN_LUA_SEARCHERS_SERVICE[] = "haylen.lua.Searchers";

// The searchers that find the Lua modules that scripts require by a name that no module of the engine, of the package or of `haylen.lua.Modules` takes, such as the modules of a plugin that keeps its scripts in a store of its own. The Lua layer asks the searchers in the order they were added after the modules of the package, and the first that knows the name gives the source of the module.
typedef struct HaylenLuaSearchersTable {
    // Adds a searcher after the searchers added before it, under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject searcher, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a searcher, so `require` no longer asks it.
    HaylenResult (*remove)(void* self, HaylenHandle searcher, HaylenError* error);
} HaylenLuaSearchersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenLuaAutoloadsTable`.
static const char HAYLEN_LUA_AUTOLOADS_SERVICE[] = "haylen.lua.Autoloads";

// The autoloads that plugins add to an app that runs Lua, app-wide modules that live as long as the app and receive its lifecycle callbacks, as the autoloads of `lua.autoloads` of `haylen.json` do. An autoload that a plugin adds before the app starts loads before the autoloads of the app, and one that it adds while the app runs loads at once. Each autoload takes the name that `haylen.autoload` gives its module, such as `playerData` for `state.player-data`.
typedef struct HaylenLuaAutoloadsTable {
    // Adds an autoload under an owner whose end stops it, calling the `stop` of its table, and takes it out of `haylen.autoloads`.
    HaylenResult (*add)(void* self, HaylenObject autoload, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Stops an autoload and takes it out of `haylen.autoloads`.
    HaylenResult (*remove)(void* self, HaylenHandle autoload, HaylenError* error);
} HaylenLuaAutoloadsTable;

#ifdef __cplusplus
}
#endif
