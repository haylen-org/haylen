// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `6c56521b25fb4f608f78642a33373ac45297b7c03cedc194969d8e87dd34259f`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenIo.h"

#ifdef __cplusplus
extern "C" {
#endif

// The assets of an app, which the asset manager of each engine loads by their paths relative to the content folder through the delivery of the content, keeps while something holds them and reloads in place in development, and the asset types that read them, whose one registry holds the types of the engine and the types that plugins add.

// The next bytes of a converted file.
typedef struct HaylenAssetsConverterChunk {
    HaylenStruct header;
    HaylenBytes data;
} HaylenAssetsConverterChunk;

// The id of the type of `HaylenAssetsConverterChunk`, the hash of `haylen.assets.Converter.Chunk`.
static const uint64_t HAYLEN_ASSETS_CONVERTER_CHUNK_TYPE = 0xE871E213A79B27C2ULL;

// What the type is.
typedef struct HaylenAssetsTypeDescription {
    HaylenStruct header;
    HaylenString name;
    bool reloads;
    HaylenString value;
} HaylenAssetsTypeDescription;

// The id of the type of `HaylenAssetsTypeDescription`, the hash of `haylen.assets.Type.Description`.
static const uint64_t HAYLEN_ASSETS_TYPE_DESCRIPTION_TYPE = 0x415B512720190A23ULL;

// One extension of the files that load as the type when a load names no type.
typedef struct HaylenAssetsTypeExtension {
    HaylenStruct header;
    HaylenString text;
} HaylenAssetsTypeExtension;

// The id of the type of `HaylenAssetsTypeExtension`, the hash of `haylen.assets.Type.Extension`.
static const uint64_t HAYLEN_ASSETS_TYPE_EXTENSION_TYPE = 0x10AEAEA04F4C9DD8ULL;

// One option that the loads of the type take.
typedef struct HaylenAssetsTypeOption {
    HaylenStruct header;
    HaylenString name;
} HaylenAssetsTypeOption;

// The id of the type of `HaylenAssetsTypeOption`, the hash of `haylen.assets.Type.Option`.
static const uint64_t HAYLEN_ASSETS_TYPE_OPTION_TYPE = 0xBE310A9309812C3AULL;

// An asset that the asset needs before it is finalized, such as an image that its file names.
typedef struct HaylenAssetsAssetDependency {
    HaylenStruct header;
    HaylenString type;
    HaylenString path;
} HaylenAssetsAssetDependency;

// The id of the type of `HaylenAssetsAssetDependency`, the hash of `haylen.assets.Asset.Dependency`.
static const uint64_t HAYLEN_ASSETS_ASSET_DEPENDENCY_TYPE = 0xDE1FD9BC2E95C488ULL;

// What one load of an asset asks for.
typedef struct HaylenAssetsAssetRequest {
    HaylenStruct header;
    HaylenString path;
    HaylenVariant options;
} HaylenAssetsAssetRequest;

// The id of the type of `HaylenAssetsAssetRequest`, the hash of `haylen.assets.Asset.Request`.
static const uint64_t HAYLEN_ASSETS_ASSET_REQUEST_TYPE = 0xC3416735968DE3D6ULL;

// What a preload of a group tells.
enum HaylenAssetsAssetsGroupEventKind { HAYLEN_ASSETS_ASSETS_GROUP_EVENT_KIND_PROGRESS = 0, HAYLEN_ASSETS_ASSETS_GROUP_EVENT_KIND_LOADED = 1 };

// How a load in the background ended.
typedef struct HaylenAssetsAssetsLoaded {
    HaylenStruct header;
    HaylenHandle asset;
    HaylenString code;
    HaylenString message;
} HaylenAssetsAssetsLoaded;

// The id of the type of `HaylenAssetsAssetsLoaded`, the hash of `haylen.assets.Assets.Loaded`.
static const uint64_t HAYLEN_ASSETS_ASSETS_LOADED_TYPE = 0x214CEA9E07087A99ULL;

// What a group holds, one file or every file of a folder.
typedef struct HaylenAssetsAssetsGroupEntry {
    HaylenStruct header;
    HaylenString path;
    HaylenString type;
    HaylenVariant options;
} HaylenAssetsAssetsGroupEntry;

// The id of the type of `HaylenAssetsAssetsGroupEntry`, the hash of `haylen.assets.Assets.GroupEntry`.
static const uint64_t HAYLEN_ASSETS_ASSETS_GROUP_ENTRY_TYPE = 0x10E3F6393797E141ULL;

// An asset of a group that did not load.
typedef struct HaylenAssetsAssetsGroupFailure {
    HaylenStruct header;
    HaylenString type;
    HaylenString path;
    HaylenString code;
    HaylenString message;
} HaylenAssetsAssetsGroupFailure;

// The id of the type of `HaylenAssetsAssetsGroupFailure`, the hash of `haylen.assets.Assets.GroupFailure`.
static const uint64_t HAYLEN_ASSETS_ASSETS_GROUP_FAILURE_TYPE = 0xF2D9C4CDCFF0D67FULL;

// One event of the preload of a group, which stays valid while the callback runs.
typedef struct HaylenAssetsAssetsGroupEvent {
    HaylenStruct header;
    uint32_t kind;
    float progress;
    const HaylenAssetsAssetsGroupFailure* failures;
    size_t failuresCount;
} HaylenAssetsAssetsGroupEvent;

// The id of the type of `HaylenAssetsAssetsGroupEvent`, the hash of `haylen.assets.Assets.GroupEvent`.
static const uint64_t HAYLEN_ASSETS_ASSETS_GROUP_EVENT_TYPE = 0x7A081C7B0309BDE5ULL;

// A group of assets and how far it is.
typedef struct HaylenAssetsAssetsGroup {
    HaylenStruct header;
    HaylenString name;
    bool loaded;
    float progress;
} HaylenAssetsAssetsGroup;

// The id of the type of `HaylenAssetsAssetsGroup`, the hash of `haylen.assets.Assets.Group`.
static const uint64_t HAYLEN_ASSETS_ASSETS_GROUP_TYPE = 0x56CD8BC2EEDBA207ULL;

// The path of one asset of a group.
typedef struct HaylenAssetsAssetsGroupPath {
    HaylenStruct header;
    HaylenString path;
} HaylenAssetsAssetsGroupPath;

// The id of the type of `HaylenAssetsAssetsGroupPath`, the hash of `haylen.assets.Assets.GroupPath`.
static const uint64_t HAYLEN_ASSETS_ASSETS_GROUP_PATH_TYPE = 0x0404188BC9232E30ULL;

// Turns the files of a format into files that an existing asset type reads, such as an image of a studio into a KTX2 texture or a scene of an editor into a GLB model, so their loads keep the options, the cache, the value and the reloads of that type. The asset manager reads each file on the I/O pool, and the converter runs on a thread of the task pool, or on the frame thread for a load that answers at once, so it keeps no state of a file. The converter stays valid while it is added.
typedef struct HaylenAssetsConverterTable {
    // Writes the bytes of the converted file into the sink, in order, failing with `invalid` for options that it does not take and with `failed` for a file that does not convert. The converted file holds at most as many bytes as a whole read of the package, and the reader of the asset type checks them as it checks any file. The files that it names beside itself, such as the images of a model, resolve from the folder of the source file.
    HaylenResult (*convert)(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenSink chunks, HaylenError* error);
} HaylenAssetsConverterTable;

// How the assets of one type that a plugin adds load, such as the sets of the responses of the ears of a format that the engine does not read. The asset manager reads the file of each load on the I/O pool, after the content that is not on the device came down, and the type decodes it on a thread of the task pool into an asset, which the manager finalizes on the frame thread once the assets that it depends on loaded. The type stays valid while it is added.
typedef struct HaylenAssetsTypeTable {
    // Returns what the type is, which the registry reads once as the type is added.
    void (*describe)(void* self, HaylenAssetsTypeDescription* result);
    // Writes the extensions of the files that load as the type into the sink, none for a type that every load names.
    // The pointer may be null. A call then does nothing.
    void (*listExtensions)(void* self, HaylenSink extensions);
    // Writes the options that the loads of the type take into the sink, so the manager refuses any other option before a load starts.
    // The pointer may be null. A call then does nothing.
    void (*listOptions)(void* self, HaylenSink options);
    // Decodes the file of a load into an asset, failing with `invalid` for options whose values the type does not take and with `failed` for a file that does not decode. It makes nothing that only the frame thread makes, which `Asset.finalize` does.
    HaylenResult (*decode)(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenObject* result, HaylenError* error);
} HaylenAssetsTypeTable;

// One asset that a type of a plugin decoded from a file. The manager finalizes it once on the frame thread before any load hands it out, keeps it in the cache while something holds it and lets it go once with `release`, on whatever thread its last holder lets go, and no call reaches it after that.
typedef struct HaylenAssetsAssetTable {
    // Writes the assets that the asset needs into the sink, which load through the cache with their default options before `finalize` runs and stay loaded while it runs, so `finalize` takes them with `Assets.load`, which finds them loaded.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*listDependencies)(void* self, HaylenSink dependencies, HaylenError* error);
    // Makes what only the frame thread makes, such as the objects of the device of the GPU, once before any load hands the asset out.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*finalize)(void* self, HaylenError* error);
    // Updates the asset in place from the changed file of a type that reloads, so every holder sees the new content, and keeps it as it was when the call fails.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The asset does not reload."
    HaylenResult (*reload)(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenError* error);
    // Returns the value of the asset, which stays usable while the asset lives: an object of a type that its plugin added to `haylen.core.Types`, which scripts and plugins read and call through the type registry, or the object of the engine that the `value` of its type names, such as the texture that `Textures.getInstance` returns. An object of the engine lives as long as a load holds it, and it keeps the asset until then.
    HaylenInstance (*getValue)(void* self);
    // Lets the asset go once nothing holds it, on the frame thread for an asset of a type with a `value`, which releases the handle of its object here.
    void (*release)(void* self);
} HaylenAssetsAssetTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAssetsTypesTable`.
static const char HAYLEN_ASSETS_TYPES_SERVICE[] = "haylen.assets.Types";

// The asset types of the engine, which every load finds by its name or by the extension of its file, whose one registry holds the types of the engine, such as `texture` and `sound`, and the types that plugins add here under names that start with their ids, such as `audio-sofa.hrtfSet`, so the types of plugins load through the delivery of the content, the cache, the dependencies and the reloads of development as the types of the engine do.
typedef struct HaylenAssetsTypesTable {
    // Adds an asset type until its owner ends or it is removed, failing with `invalid` for a name without the id of a plugin in front, a name that another type has, a `value` that no asset type of the engine shares, an extension without its dot and an option that every load keeps for itself.
    HaylenResult (*add)(void* self, HaylenObject type, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Puts an asset type in the place of the type of the same name, until its owner ends or it is removed, when the type it replaced loads again. The name is that of a type that another plugin added through this registry, or of a type of the engine whose objects the `value` of the replacement names, such as `texture` with the value `Texture`. It fails with `invalid` for a name that no type has, for a type whose loads hand out another kind of object and for what `add` refuses. The assets already in the cache stay as their type made them.
    HaylenResult (*replace)(void* self, HaylenObject type, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Makes the files of more extensions load as an asset type when a load names no type, until the owner ends or they are removed, such as the files of a format that a decoder of `haylen.audio.Decoders` reads as `sound`. The extensions added last answer first, before the extensions of the types. It fails with `invalid` for a type that does not exist and for an extension that is not one dot followed by a name.
    HaylenResult (*addExtensions)(void* self, HaylenString type, const HaylenString* extensions, size_t extensionsCount, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Makes the files of more extensions load as an existing asset type through a converter, until the owner ends or it is removed, such as the files `.layers` as `texture`. The extensions and converters added last answer first, before the extensions of the types, and the one before answers again once a converter leaves. The assets that a converter made stay with whoever holds them once it left, while a new load of its files, which nothing else reads, fails with the extension that lost its converter. It fails with `invalid` for a type that does not exist, for no extension and for an extension that is not one dot followed by a name.
    HaylenResult (*addConverter)(void* self, HaylenString type, const HaylenString* extensions, size_t extensionsCount, HaylenObject converter, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an asset type, a replacement, extensions or a converter, while the assets that a type made stay with whoever holds them.
    HaylenResult (*remove)(void* self, HaylenHandle type, HaylenError* error);
} HaylenAssetsTypesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAssetsAssetsTable`.
static const char HAYLEN_ASSETS_ASSETS_SERVICE[] = "haylen.assets.Assets";

// The loads of assets of every type by their paths relative to the content folder, which share the cache, the delivery of the content and the reloads of development with the loads of scripts and of the engine, so a plugin holds an asset that a script loaded as the same asset.
typedef struct HaylenAssetsAssetsTable {
    // Loads an asset now and holds it, failing with `notFound` for a type that does not exist, with `invalid` for options that the type does not take and with `failed` for a file that is missing, that is not on the device, which only a load in the background brings, or that does not load.
    HaylenResult (*load)(void* self, HaylenString type, HaylenString path, HaylenVariant options, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Loads an asset in the background, after the content that is not on the device came down, and calls the callback once on the frame thread with the asset, which it holds, or with the sentence of the failure. The end of the owner gives the load up and drops its callback.
    HaylenResult (*preload)(void* self, HaylenString type, HaylenString path, HaylenVariant options, HaylenOwner owner, HaylenCallback loaded, HaylenError* error);
    // Makes an asset now from bytes in memory instead of a file of the package, such as a picture that the plugin downloaded or an effect of particles whose text it wrote, and holds it as `load` does. Each call makes an asset of its own, which no other load shares. It fails with `notFound` for a type that does not exist, with `invalid` for options that the type does not take and with `failed` for bytes that the type cannot read.
    HaylenResult (*decode)(void* self, HaylenString type, HaylenString name, HaylenBytes bytes, HaylenVariant options, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets an asset go, which leaves the cache once nothing else holds it.
    HaylenResult (*release)(void* self, HaylenHandle asset, HaylenError* error);
    // Returns the value of an asset of a type of a plugin or of a type of the engine that shares its value, such as the texture of an asset of `texture`, which `Textures.fromInstance` takes, or the skeleton of one of `skeleton2d`, which `Skeletons2D.fromInstance` takes, or the sound of one of `sound`, which `haylen.audio.Sounds` hands the mixer, failing with `unsupported` for an asset of any other type of the engine. The value lives as long as the handle of the asset, and a plugin that keeps it for longer takes a handle of its own with `fromInstance`.
    HaylenResult (*getValue)(void* self, HaylenHandle asset, HaylenInstance* result, HaylenError* error);
    // Names a set of assets that load and leave together, such as those of a level, as the groups of scripts do, which share the names. A group that is defined again with the same entries stays as it is. With other entries, a loaded group counts as not loaded and keeps what it holds until a preload loads the new entries or it unloads, and a group that loads goes on with the new entries, whose assets the preloads that wait for it receive.
    HaylenResult (*defineGroup)(void* self, HaylenString group, const HaylenAssetsAssetsGroupEntry* entries, size_t entriesCount, HaylenError* error);
    // Loads a group in the background, after the content that is not on the device came down, and calls the callback on the frame thread as the group moves on and once it finished. The group holds its assets until `unloadGroup`, so later loads of them answer at once. The end of the owner drops the callback, and the group loads on for whoever else waits for it. A group that is loaded already answers `loaded` in a later frame.
    HaylenResult (*preloadGroup)(void* self, HaylenString group, HaylenOwner owner, HaylenCallback events, HaylenError* error);
    // Lets go of the assets of a group, which leave memory unless something else holds them. The preloads that still wait for the group end with one failure that says so.
    HaylenResult (*unloadGroup)(void* self, HaylenString group, HaylenError* error);
    // Writes every group that the app and its plugins defined into the sink, sorted by name.
    HaylenResult (*listGroups)(void* self, HaylenSink groups, HaylenError* error);
    // Returns how far a group is.
    HaylenResult (*getGroup)(void* self, HaylenString group, HaylenAssetsAssetsGroup* result, HaylenError* error);
    // Writes the path of every asset of a group into the sink, with its folders expanded.
    HaylenResult (*listGroupPaths)(void* self, HaylenString group, HaylenSink paths, HaylenError* error);
} HaylenAssetsAssetsTable;

#ifdef __cplusplus
}
#endif
