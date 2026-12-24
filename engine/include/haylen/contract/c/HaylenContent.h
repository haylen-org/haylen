// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `99753aa07f46d0571e9e871678347c55bd41b0bba571b096c98821f524a41abe`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The protected releases of apps and the delivery of their content: the content keys that plugins of the process give next to the keys that the bootstrap of a release build compiles in, the transport that downloads the content, the sources of the packs that a store installs and the files of the local content store.

// The ID of a content key that a listing writes.
typedef struct HaylenContentKeyProviderKeyId {
    HaylenStruct header;
    HaylenBytes id;
} HaylenContentKeyProviderKeyId;

// The id of the type of `HaylenContentKeyProviderKeyId`, the hash of `haylen.content.KeyProvider.KeyId`.
static const uint64_t HAYLEN_CONTENT_KEY_PROVIDER_KEY_ID_TYPE = 0xBB41089D85B45013ULL;

// The answer to a request for a key.
typedef struct HaylenContentKeyProviderAnswer {
    HaylenStruct header;
    bool given;
} HaylenContentKeyProviderAnswer;

// The id of the type of `HaylenContentKeyProviderAnswer`, the hash of `haylen.content.KeyProvider.Answer`.
static const uint64_t HAYLEN_CONTENT_KEY_PROVIDER_ANSWER_TYPE = 0xE01F1736200F8C11ULL;

// What a source reports about the pack it delivers.
enum HaylenContentPackSourceEventKind { HAYLEN_CONTENT_PACK_SOURCE_EVENT_KIND_PROGRESS = 0, HAYLEN_CONTENT_PACK_SOURCE_EVENT_KIND_DELIVERED = 1, HAYLEN_CONTENT_PACK_SOURCE_EVENT_KIND_ABSENT = 2, HAYLEN_CONTENT_PACK_SOURCE_EVENT_KIND_FAILED = 3 };

// What a source reports about the pack it delivers.
typedef struct HaylenContentPackSourceEvent {
    HaylenStruct header;
    uint32_t kind;
    uint64_t receivedBytes;
    uint64_t totalBytes;
    HaylenString folder;
    HaylenString message;
} HaylenContentPackSourceEvent;

// The id of the type of `HaylenContentPackSourceEvent`, the hash of `haylen.content.PackSource.Event`.
static const uint64_t HAYLEN_CONTENT_PACK_SOURCE_EVENT_TYPE = 0x6A644D43695DD5F9ULL;

// The name of a file that a listing writes.
typedef struct HaylenContentStoreFilesName {
    HaylenStruct header;
    HaylenString name;
} HaylenContentStoreFilesName;

// The id of the type of `HaylenContentStoreFilesName`, the hash of `haylen.content.StoreFiles.Name`.
static const uint64_t HAYLEN_CONTENT_STORE_FILES_NAME_TYPE = 0x40887B80C8BD01D0ULL;

// Where the content that the start waits for stands.
typedef struct HaylenContentUpdateScreenProgress {
    HaylenStruct header;
    uint64_t receivedBytes;
    uint64_t totalBytes;
    bool failed;
    bool canQuit;
    HaylenString status;
} HaylenContentUpdateScreenProgress;

// The id of the type of `HaylenContentUpdateScreenProgress`, the hash of `haylen.content.UpdateScreen.Progress`.
static const uint64_t HAYLEN_CONTENT_UPDATE_SCREEN_PROGRESS_TYPE = 0x9E02AF0C606A600FULL;

// What the person asks after the content failed to come.
enum HaylenContentUpdateScreensAction { HAYLEN_CONTENT_UPDATE_SCREENS_ACTION_RETRY = 0, HAYLEN_CONTENT_UPDATE_SCREENS_ACTION_QUIT = 1 };

// What the content manager does.
enum HaylenContentDownloadsStatus { HAYLEN_CONTENT_DOWNLOADS_STATUS_IDLE = 0, HAYLEN_CONTENT_DOWNLOADS_STATUS_CHECKING = 1, HAYLEN_CONTENT_DOWNLOADS_STATUS_DOWNLOADING = 2, HAYLEN_CONTENT_DOWNLOADS_STATUS_READY = 3, HAYLEN_CONTENT_DOWNLOADS_STATUS_FAILED = 4 };

// What the content manager does now.
typedef struct HaylenContentDownloadsState {
    HaylenStruct header;
    uint32_t status;
    uint64_t generation;
    uint64_t receivedBytes;
    uint64_t totalBytes;
    HaylenString code;
    HaylenString message;
} HaylenContentDownloadsState;

// The id of the type of `HaylenContentDownloadsState`, the hash of `haylen.content.Downloads.State`.
static const uint64_t HAYLEN_CONTENT_DOWNLOADS_STATE_TYPE = 0xB6C73C68E2CD4097ULL;

// The end of a download.
typedef struct HaylenContentDownloadsFinished {
    HaylenStruct header;
    HaylenString code;
    HaylenString message;
} HaylenContentDownloadsFinished;

// The id of the type of `HaylenContentDownloadsFinished`, the hash of `haylen.content.Downloads.Finished`.
static const uint64_t HAYLEN_CONTENT_DOWNLOADS_FINISHED_TYPE = 0x2FDFF2BD3D4677E4ULL;

// The answer of a check of the channel.
typedef struct HaylenContentDownloadsChecked {
    HaylenStruct header;
    bool available;
    uint64_t generation;
    uint64_t downloadBytes;
    HaylenString code;
    HaylenString message;
} HaylenContentDownloadsChecked;

// The id of the type of `HaylenContentDownloadsChecked`, the hash of `haylen.content.Downloads.Checked`.
static const uint64_t HAYLEN_CONTENT_DOWNLOADS_CHECKED_TYPE = 0x654E64F4B50656C3ULL;

// What happened to a download.
enum HaylenContentTransportEventKind { HAYLEN_CONTENT_TRANSPORT_EVENT_KIND_STARTED = 0, HAYLEN_CONTENT_TRANSPORT_EVENT_KIND_RECEIVED = 1, HAYLEN_CONTENT_TRANSPORT_EVENT_KIND_COMPLETED = 2, HAYLEN_CONTENT_TRANSPORT_EVENT_KIND_FAILED = 3 };

// Why a download failed.
enum HaylenContentTransportFailureReason { HAYLEN_CONTENT_TRANSPORT_FAILURE_REASON_OFFLINE = 0, HAYLEN_CONTENT_TRANSPORT_FAILURE_REASON_TIMEOUT = 1, HAYLEN_CONTENT_TRANSPORT_FAILURE_REASON_CANCELLED = 2, HAYLEN_CONTENT_TRANSPORT_FAILURE_REASON_NETWORK = 3, HAYLEN_CONTENT_TRANSPORT_FAILURE_REASON_TLS = 4, HAYLEN_CONTENT_TRANSPORT_FAILURE_REASON_RANGE_UNSUPPORTED = 5, HAYLEN_CONTENT_TRANSPORT_FAILURE_REASON_STATUS = 6, HAYLEN_CONTENT_TRANSPORT_FAILURE_REASON_INTERRUPTED = 7 };

// What one download asks for.
typedef struct HaylenContentTransportRequest {
    HaylenStruct header;
    HaylenString url;
    uint64_t offset;
    uint64_t size;
    uint64_t maximumSize;
    uint64_t fileSize;
    uint64_t held;
    HaylenString validator;
    uint64_t timeoutMilliseconds;
} HaylenContentTransportRequest;

// The id of the type of `HaylenContentTransportRequest`, the hash of `haylen.content.Transport.Request`.
static const uint64_t HAYLEN_CONTENT_TRANSPORT_REQUEST_TYPE = 0x73C8FEB405D22E6BULL;

// What happened to a download, with what it carries.
typedef struct HaylenContentTransportEvent {
    HaylenStruct header;
    uint32_t kind;
    bool resumed;
    bool whole;
    HaylenString validator;
    uint64_t fileSize;
    HaylenBytes data;
    uint32_t reason;
    int32_t status;
    HaylenString message;
} HaylenContentTransportEvent;

// The id of the type of `HaylenContentTransportEvent`, the hash of `haylen.content.Transport.Event`.
static const uint64_t HAYLEN_CONTENT_TRANSPORT_EVENT_TYPE = 0x403E74DE8223EF52ULL;

// Gives the content keys that decrypt a protected release by their IDs, such as the keys that the service of an online game gives once the player signed in. Every thread asks it, the engine wipes every key once it derived its subkeys, and no key ever reaches Lua. The engine lets the provider go once with `release`, and no call reaches it after that.
typedef struct HaylenContentKeyProviderTable {
    // Writes the ID of every key that the provider holds.
    HaylenResult (*getKeyIds)(void* self, HaylenSink ids, HaylenError* error);
    // Writes the 32 bytes of the key of an ID into the memory of a data view, and answers whether the provider holds the key.
    HaylenResult (*getKey)(void* self, HaylenBytes id, varn_dataview* target, bool* result, HaylenError* error);
    // Asks for a key that the provider does not hold yet, such as the key of later content, and calls the callback once, from any thread, with whether `getKey` gives it now. A provider that holds its keys from the start answers at once that it does not give it.
    HaylenResult (*requestKey)(void* self, HaylenBytes id, HaylenCallback done, HaylenError* error);
    // Lets the provider go once it was removed and no release asks it anymore.
    void (*release)(void* self);
} HaylenContentKeyProviderTable;

// Delivers packs, the content that a store installs apart from the app, such as an expansion that a store delivers on request. When the app loads an asset of a pack that the device lacks, the content manager asks each source in turn before it downloads from the content server. The registry lets the source go once with `release`, and no call reaches it after that.
typedef struct HaylenContentPackSourceTable {
    // Delivers the pack with the name and reports it through the callback on the frame thread, any number of `progress` events and then exactly one `delivered`, `absent` or `failed`.
    HaylenResult (*acquire)(void* self, HaylenString pack, HaylenCallback events, HaylenError* error);
    // Lets the source go, after which no call reaches it.
    void (*release)(void* self);
} HaylenContentPackSourceTable;

// Opens the local content stores of apps, such as a storage of a device that a port or a plugin of the process knows. The registry lets the store go once with `release`, and no call reaches it after that.
typedef struct HaylenContentStoreTable {
    // Opens the files of the content store of the app with the identifier.
    HaylenResult (*open)(void* self, HaylenString identifier, HaylenObject* result, HaylenError* error);
    // Lets the store go, after which no call reaches it.
    void (*release)(void* self);
} HaylenContentStoreTable;

// The files of the local content store of one app by their names, which use `/` between folders, such as the files that a port keeps in a storage of its device. Reads of ranges may run on several threads at once, and the store makes every other call from one thread at a time. A call fails with `denied` when the device refuses the access, with `outOfMemory` when the device has no room left for the bytes and with `failed` when a file does not read or write. The content manager lets the files go once with `release`, and no call reaches them after that.
typedef struct HaylenContentStoreFilesTable {
    // Returns whether a file exists.
    HaylenResult (*exists)(void* self, HaylenString name, bool* result, HaylenError* error);
    // Returns the size of a file, zero when it does not exist.
    HaylenResult (*getSize)(void* self, HaylenString name, uint64_t* result, HaylenError* error);
    // Fills the whole memory of the view from an offset of a file, failing with `failed` when the file ends first.
    HaylenResult (*readRange)(void* self, HaylenString name, uint64_t offset, varn_dataview* target, HaylenError* error);
    // Replaces a file with the bytes, durably once the call returns.
    HaylenResult (*write)(void* self, HaylenString name, HaylenBytes data, HaylenError* error);
    // Adds the bytes to the end of a file, which it creates when it is missing, and returns the offset where they start. They are durable only once `sync` returns. A failure leaves the file as it was, so the bytes of the next call never follow a part of the refused ones.
    HaylenResult (*append)(void* self, HaylenString name, HaylenBytes data, uint64_t* result, HaylenError* error);
    // Makes the bytes that `append` added to a file durable.
    HaylenResult (*sync)(void* self, HaylenString name, HaylenError* error);
    // Shortens a file to the size.
    HaylenResult (*truncate)(void* self, HaylenString name, uint64_t size, HaylenError* error);
    // Removes a file, and does nothing for a file that does not exist.
    HaylenResult (*remove)(void* self, HaylenString name, HaylenError* error);
    // Writes the names of the files in a folder into the sink.
    HaylenResult (*list)(void* self, HaylenString folder, HaylenSink names, HaylenError* error);
    // Returns the bytes that the store may still add before the device refuses them.
    HaylenResult (*getAvailableSpace)(void* self, uint64_t* result, HaylenError* error);
    // Lets the files go, after which no call reaches it.
    void (*release)(void* self);
} HaylenContentStoreFilesTable;

// A screen that a plugin implements, which shows the content that the start of the app waits for, such as a screen in the art of the app with a game to play while it downloads.
typedef struct HaylenContentUpdateScreenTable {
    // Shows the screen, once the start of the app waits for content that downloads or that failed to come.
    HaylenResult (*show)(void* self, HaylenError* error);
    // Runs once in each frame while the screen shows, with the progress of the content.
    // The pointer may be null. A call then does nothing.
    HaylenResult (*update)(void* self, const HaylenContentUpdateScreenProgress* progress, HaylenError* error);
    // Draws the screen in each frame that draws while it shows, through `haylen.graphics2d.Canvases2D`.
    HaylenResult (*render)(void* self, HaylenError* error);
    // Hides the screen, once the content came, or the screen leaves the registry.
    void (*hide)(void* self);
} HaylenContentUpdateScreenTable;

// One download that a transport runs for the content manager. The content manager lets it go once with `release`, which ends a download that still runs without reporting anything more, and no call reaches it after that.
typedef struct HaylenContentTransferTable {
    // Ends the download, which reports the event `failed` with the reason `cancelled`.
    void (*cancel)(void* self);
    // Returns whether the download still runs.
    bool (*isActive)(void* self);
    // Lets the download go, which ends it without reporting anything more if it still runs.
    void (*release)(void* self);
} HaylenContentTransferTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenContentKeyProvidersTable`.
static const char HAYLEN_CONTENT_KEY_PROVIDERS_SERVICE[] = "haylen.content.KeyProviders";

// The providers of content keys that plugins of the process add, which every protected release of the process asks after the keys that the bootstrap of the release build compiles in, so a plugin of the process that starts before the first app gives the keys that open its release.
typedef struct HaylenContentKeyProvidersTable {
    // Adds a provider of content keys after the bootstrap and the providers added before it, under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject provider, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a provider of content keys, so the releases that open from then on no longer ask it.
    HaylenResult (*remove)(void* self, HaylenHandle provider, HaylenError* error);
} HaylenContentKeyProvidersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenContentPackSourcesTable`.
static const char HAYLEN_CONTENT_PACK_SOURCES_SERVICE[] = "haylen.content.PackSources";

// The sources of packs that plugins add, which the content manager asks in turn for a pack that the device lacks before it downloads from the content server, so the native plugin of a store delivers its packs without the code that loads an asset knowing where it comes from.
typedef struct HaylenContentPackSourcesTable {
    // Adds a source of packs after the sources added before it, under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a source of packs, so the deliveries that start from then on no longer ask it.
    HaylenResult (*remove)(void* self, HaylenHandle source, HaylenError* error);
} HaylenContentPackSourcesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenContentStoresTable`.
static const char HAYLEN_CONTENT_STORES_SERVICE[] = "haylen.content.Stores";

// The local content stores that plugins of the process add, whose last one added opens the content store of every protected release that the process opens from then on, in the place of the store of the platform, such as the storage of a device that a plugin of a port knows.
typedef struct HaylenContentStoresTable {
    // Adds a store, which opens the content stores of the releases that open from then on, under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject store, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a store, so the releases that open from then on take the store added before it or the store of the platform.
    HaylenResult (*remove)(void* self, HaylenHandle store, HaylenError* error);
} HaylenContentStoresTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenContentUpdateScreensTable`.
static const char HAYLEN_CONTENT_UPDATE_SCREENS_SERVICE[] = "haylen.content.UpdateScreens";

// The screens that plugins add, which show the content that the start of the app waits for in place of the screen that the engine draws: the progress of its download and, after a failure, its reason with the actions of the person. The screen added last shows, the screen of the engine shows while no plugin added one, and it shows in place of a screen whose function fails, with the failure in the log. A screen hears the input of the player through `haylen.input.Filters`.
typedef struct HaylenContentUpdateScreensTable {
    // Adds a screen under an owner, whose end removes it. It shows from the next frame that waits for content.
    HaylenResult (*add)(void* self, HaylenObject screen, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a screen. A screen that shows hides first, and the screen added before it, or the screen of the engine, shows in its place.
    HaylenResult (*remove)(void* self, HaylenHandle screen, HaylenError* error);
    // Does what the person asked on the screen that shows. Fails with `unsupported` while no download failed and for `quit` on a platform that keeps apps from closing themselves, such as iOS.
    HaylenResult (*perform)(void* self, uint32_t action, HaylenError* error);
} HaylenContentUpdateScreensTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenContentDownloadsTable`.
static const char HAYLEN_CONTENT_DOWNLOADS_SERVICE[] = "haylen.content.Downloads";

// The content that the app downloads: whether an asset is on the device, the assets to bring before a level needs them, and the updates of the content, such as for a screen of a plugin that shows the downloads.
typedef struct HaylenContentDownloadsTable {
    // Returns what the content manager does now.
    HaylenResult (*getState)(void* self, HaylenContentDownloadsState* result, HaylenError* error);
    // Returns whether an asset is on the device and readable now, so loading it never waits.
    HaylenResult (*isLocal)(void* self, HaylenString path, bool* result, HaylenError* error);
    // Returns whether every asset of a preload group is on the device, so loading the group never waits. The function `prefetch` brings the paths that `Assets.listGroupPaths` writes.
    HaylenResult (*isGroupLocal)(void* self, HaylenString group, bool* result, HaylenError* error);
    // Brings assets that the device lacks, so later loads never wait for the network.
    HaylenResult (*prefetch)(void* self, const HaylenString* paths, size_t pathsCount, HaylenOwner owner, HaylenCallback finished, HaylenError* error);
    // Asks the channel for newer content.
    HaylenResult (*check)(void* self, HaylenOwner owner, HaylenCallback checked, HaylenError* error);
    // Installs the newer content of the channel as the content of the next start, checking first when no check found it.
    HaylenResult (*download)(void* self, HaylenOwner owner, HaylenCallback finished, HaylenError* error);
    // Starts the app again on the update that is ready.
    HaylenResult (*apply)(void* self, HaylenError* error);
    // Stops the check or the download that runs, which then fails.
    void (*cancel)(void* self);
} HaylenContentDownloadsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenContentTransportTable`.
static const char HAYLEN_CONTENT_TRANSPORT_SERVICE[] = "haylen.content.Transport";

// Downloads the immutable files that serve protected content, whole or by byte range, for the content manager: the built-in plugin `haylen.content.http` over HTTP, or a plugin that the app chooses in its place, such as one that downloads through the network of a store. A transport checks every response before a byte reaches the caller: its status, the range that the server sent and the length. A server may answer a range with the whole file, as a content delivery network does with a file it has not cached yet, and the transport then reports `whole` and streams the whole file.
typedef struct HaylenContentTransportTable {
    // Starts a download and reports what happens to it through the callback on the frame thread: `started` once, any number of `received` and then exactly one `completed` or `failed`, and nothing after that or after the transfer is released.
    HaylenResult (*fetch)(void* self, const HaylenContentTransportRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error);
} HaylenContentTransportTable;

#ifdef __cplusplus
}
#endif
