// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `4accf15f521bbc975b5cae68667419fe5b7938c7e8608da94dc94a16f04bcaf0`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

#ifdef __cplusplus
extern "C" {
#endif

// The files that the app keeps for the person, which the built-in plugin `haylen.storage` provides: the preferences of the app, the sections of the settings that subsystems and plugins keep in them, and the resume state, which brings the app back where it was after the system ended it in the background.

// The answer of a call that returns nothing.
typedef struct HaylenStorageSaveBackendDone {
    HaylenStruct header;
    HaylenString code;
    HaylenString message;
} HaylenStorageSaveBackendDone;

// The id of the type of `HaylenStorageSaveBackendDone`, the hash of `haylen.storage.SaveBackend.Done`.
static const uint64_t HAYLEN_STORAGE_SAVE_BACKEND_DONE_TYPE = 0xCB93336186BC8D8CULL;

// The answer of a download.
typedef struct HaylenStorageSaveBackendDownloaded {
    HaylenStruct header;
    bool found;
    HaylenBytes bytes;
    HaylenString version;
    HaylenString code;
    HaylenString message;
} HaylenStorageSaveBackendDownloaded;

// The id of the type of `HaylenStorageSaveBackendDownloaded`, the hash of `haylen.storage.SaveBackend.Downloaded`.
static const uint64_t HAYLEN_STORAGE_SAVE_BACKEND_DOWNLOADED_TYPE = 0xA0BEC96EAD5B57E5ULL;

// The answer of a listing.
typedef struct HaylenStorageSaveBackendListed {
    HaylenStruct header;
    HaylenVariant slots;
    HaylenString code;
    HaylenString message;
} HaylenStorageSaveBackendListed;

// The id of the type of `HaylenStorageSaveBackendListed`, the hash of `haylen.storage.SaveBackend.Listed`.
static const uint64_t HAYLEN_STORAGE_SAVE_BACKEND_LISTED_TYPE = 0xB52795B0AF3D6E65ULL;

// The answer of a read.
typedef struct HaylenStorageFilesContent {
    HaylenStruct header;
    bool found;
    HaylenBytes bytes;
    HaylenString code;
    HaylenString message;
} HaylenStorageFilesContent;

// The id of the type of `HaylenStorageFilesContent`, the hash of `haylen.storage.Files.Content`.
static const uint64_t HAYLEN_STORAGE_FILES_CONTENT_TYPE = 0xA24D2F4DD862DC61ULL;

// The answer of a write.
typedef struct HaylenStorageFilesWritten {
    HaylenStruct header;
    HaylenString code;
    HaylenString message;
} HaylenStorageFilesWritten;

// The id of the type of `HaylenStorageFilesWritten`, the hash of `haylen.storage.Files.Written`.
static const uint64_t HAYLEN_STORAGE_FILES_WRITTEN_TYPE = 0x7CF81409DE425023ULL;

// The answer of a removal.
typedef struct HaylenStorageFilesRemoved {
    HaylenStruct header;
    bool removed;
    HaylenString code;
    HaylenString message;
} HaylenStorageFilesRemoved;

// The id of the type of `HaylenStorageFilesRemoved`, the hash of `haylen.storage.Files.Removed`.
static const uint64_t HAYLEN_STORAGE_FILES_REMOVED_TYPE = 0x5AB9D458F0A9B560ULL;

// The answer of a listing.
typedef struct HaylenStorageFilesListing {
    HaylenStruct header;
    const HaylenString* paths;
    size_t pathsCount;
    HaylenString code;
    HaylenString message;
} HaylenStorageFilesListing;

// The id of the type of `HaylenStorageFilesListing`, the hash of `haylen.storage.Files.Listing`.
static const uint64_t HAYLEN_STORAGE_FILES_LISTING_TYPE = 0x501461AB3EED76FCULL;

// How a file is written.
typedef struct HaylenStorageFilesWriteOptions {
    HaylenStruct header;
    bool durable;
    HaylenOwner owner;
} HaylenStorageFilesWriteOptions;

// The id of the type of `HaylenStorageFilesWriteOptions`, the hash of `haylen.storage.Files.WriteOptions`.
static const uint64_t HAYLEN_STORAGE_FILES_WRITE_OPTIONS_TYPE = 0x85D827EBA50944F7ULL;

// What an import does when the slot of the device and the imported copy both changed. A copy that goes on from the other one never asks.
enum HaylenStorageSaveSlotsImportPolicy { HAYLEN_STORAGE_SAVE_SLOTS_IMPORT_POLICY_REFUSE = 0, HAYLEN_STORAGE_SAVE_SLOTS_IMPORT_POLICY_REPLACE = 1, HAYLEN_STORAGE_SAVE_SLOTS_IMPORT_POLICY_KEEP = 2 };

// How the copy of the device and the one from outside stand after an import, a push or a pull.
enum HaylenStorageSaveSlotsSyncState { HAYLEN_STORAGE_SAVE_SLOTS_SYNC_STATE_STORED = 0, HAYLEN_STORAGE_SAVE_SLOTS_SYNC_STATE_REPLACED = 1, HAYLEN_STORAGE_SAVE_SLOTS_SYNC_STATE_UNCHANGED = 2, HAYLEN_STORAGE_SAVE_SLOTS_SYNC_STATE_BEHIND = 3, HAYLEN_STORAGE_SAVE_SLOTS_SYNC_STATE_CONFLICT = 4 };

// What a slot tells without its data, for a menu that loads a game.
typedef struct HaylenStorageSaveSlotsInfo {
    HaylenStruct header;
    HaylenString slot;
    HaylenString id;
    int64_t savedAt;
    HaylenString summary;
    int32_t version;
    bool recovered;
    bool damaged;
} HaylenStorageSaveSlotsInfo;

// The id of the type of `HaylenStorageSaveSlotsInfo`, the hash of `haylen.storage.SaveSlots.Info`.
static const uint64_t HAYLEN_STORAGE_SAVE_SLOTS_INFO_TYPE = 0x6ED86F9E68456EA3ULL;

// What a write keeps.
typedef struct HaylenStorageSaveSlotsSave {
    HaylenStruct header;
    HaylenString slot;
    HaylenString data;
    HaylenString summary;
    HaylenOwner owner;
} HaylenStorageSaveSlotsSave;

// The id of the type of `HaylenStorageSaveSlotsSave`, the hash of `haylen.storage.SaveSlots.Save`.
static const uint64_t HAYLEN_STORAGE_SAVE_SLOTS_SAVE_TYPE = 0x404B2CCF5549B012ULL;

// The answer of a write.
typedef struct HaylenStorageSaveSlotsWritten {
    HaylenStruct header;
    HaylenStorageSaveSlotsInfo info;
    HaylenString code;
    HaylenString message;
} HaylenStorageSaveSlotsWritten;

// The id of the type of `HaylenStorageSaveSlotsWritten`, the hash of `haylen.storage.SaveSlots.Written`.
static const uint64_t HAYLEN_STORAGE_SAVE_SLOTS_WRITTEN_TYPE = 0x5C27C479DB6BF762ULL;

// The answer of a read.
typedef struct HaylenStorageSaveSlotsLoaded {
    HaylenStruct header;
    bool found;
    HaylenString data;
    HaylenString code;
    HaylenString message;
} HaylenStorageSaveSlotsLoaded;

// The id of the type of `HaylenStorageSaveSlotsLoaded`, the hash of `haylen.storage.SaveSlots.Loaded`.
static const uint64_t HAYLEN_STORAGE_SAVE_SLOTS_LOADED_TYPE = 0x7B5B20A64EBFD6FEULL;

// The answer of a removal.
typedef struct HaylenStorageSaveSlotsRemoved {
    HaylenStruct header;
    bool removed;
    HaylenString code;
    HaylenString message;
} HaylenStorageSaveSlotsRemoved;

// The id of the type of `HaylenStorageSaveSlotsRemoved`, the hash of `haylen.storage.SaveSlots.Removed`.
static const uint64_t HAYLEN_STORAGE_SAVE_SLOTS_REMOVED_TYPE = 0x1E559F4634CC209DULL;

// The answer of a listing.
typedef struct HaylenStorageSaveSlotsListing {
    HaylenStruct header;
    const HaylenStorageSaveSlotsInfo* slots;
    size_t slotsCount;
    HaylenString code;
    HaylenString message;
} HaylenStorageSaveSlotsListing;

// The id of the type of `HaylenStorageSaveSlotsListing`, the hash of `haylen.storage.SaveSlots.Listing`.
static const uint64_t HAYLEN_STORAGE_SAVE_SLOTS_LISTING_TYPE = 0xF43B2C9C053E0789ULL;

// The answer of an export.
typedef struct HaylenStorageSaveSlotsExported {
    HaylenStruct header;
    bool found;
    HaylenBytes bytes;
    HaylenString code;
    HaylenString message;
} HaylenStorageSaveSlotsExported;

// The id of the type of `HaylenStorageSaveSlotsExported`, the hash of `haylen.storage.SaveSlots.Exported`.
static const uint64_t HAYLEN_STORAGE_SAVE_SLOTS_EXPORTED_TYPE = 0x131810F7A0184D5CULL;

// The answer of an import.
typedef struct HaylenStorageSaveSlotsImported {
    HaylenStruct header;
    uint32_t state;
    HaylenString code;
    HaylenString message;
} HaylenStorageSaveSlotsImported;

// The id of the type of `HaylenStorageSaveSlotsImported`, the hash of `haylen.storage.SaveSlots.Imported`.
static const uint64_t HAYLEN_STORAGE_SAVE_SLOTS_IMPORTED_TYPE = 0x796F35511A916B47ULL;

// A part of the bytes that a codec answers.
typedef struct HaylenStorageFileCodecChunk {
    HaylenStruct header;
    HaylenBytes bytes;
} HaylenStorageFileCodecChunk;

// The id of the type of `HaylenStorageFileCodecChunk`, the hash of `haylen.storage.FileCodec.Chunk`.
static const uint64_t HAYLEN_STORAGE_FILE_CODEC_CHUNK_TYPE = 0xE37FFE0EBA2B6C66ULL;

// What the launch found of a section from the run before.
typedef struct HaylenStorageResumeStoreRestored {
    HaylenStruct header;
    HaylenString value;
    double age;
} HaylenStorageResumeStoreRestored;

// The id of the type of `HaylenStorageResumeStoreRestored`, the hash of `haylen.storage.ResumeStore.Restored`.
static const uint64_t HAYLEN_STORAGE_RESUME_STORE_RESTORED_TYPE = 0x72E264001C8435D7ULL;

// What the player chose in a conflict, in the words of the policies of an import.
enum HaylenStorageCloudSavesChoice { HAYLEN_STORAGE_CLOUD_SAVES_CHOICE_KEEP = 0, HAYLEN_STORAGE_CLOUD_SAVES_CHOICE_REPLACE = 1, HAYLEN_STORAGE_CLOUD_SAVES_CHOICE_MERGE = 2 };

// The answer of a push, a pull or a resolution.
typedef struct HaylenStorageCloudSavesSynced {
    HaylenStruct header;
    uint32_t state;
    HaylenStorageSaveSlotsInfo device;
    HaylenStorageSaveSlotsInfo cloud;
    HaylenString code;
    HaylenString message;
} HaylenStorageCloudSavesSynced;

// The id of the type of `HaylenStorageCloudSavesSynced`, the hash of `haylen.storage.CloudSaves.Synced`.
static const uint64_t HAYLEN_STORAGE_CLOUD_SAVES_SYNCED_TYPE = 0x81EEDEFF5D5AA5CEULL;

// The choice of a player between the two copies of a conflict.
typedef struct HaylenStorageCloudSavesResolution {
    HaylenStruct header;
    HaylenString slot;
    HaylenString device;
    HaylenString cloud;
    uint32_t choice;
    HaylenString data;
    HaylenString summary;
    HaylenOwner owner;
} HaylenStorageCloudSavesResolution;

// The id of the type of `HaylenStorageCloudSavesResolution`, the hash of `haylen.storage.CloudSaves.Resolution`.
static const uint64_t HAYLEN_STORAGE_CLOUD_SAVES_RESOLUTION_TYPE = 0x01C99F5EE3494BF6ULL;

// The answer of a listing.
typedef struct HaylenStorageCloudSavesListing {
    HaylenStruct header;
    const HaylenStorageSaveSlotsInfo* slots;
    size_t slotsCount;
    HaylenString code;
    HaylenString message;
} HaylenStorageCloudSavesListing;

// The id of the type of `HaylenStorageCloudSavesListing`, the hash of `haylen.storage.CloudSaves.Listing`.
static const uint64_t HAYLEN_STORAGE_CLOUD_SAVES_LISTING_TYPE = 0x01B2888B52DD0824ULL;

// A section of the settings that a subsystem or a plugin keeps for the person in the preferences of the app, under one key, such as the volumes of the audio buses. The section turns its state into JSON and back itself, so the storage knows nothing of it.
typedef struct HaylenStorageSettingsSectionTable {
    // Returns the JSON text of the object that the preferences hold under the key, an empty object when they hold none, with the state of the section written into it. Keys that the section does not own stay as they are, since the app may keep its own keys there.
    HaylenResult (*capture)(void* self, HaylenString stored, HaylenString* result, HaylenError* error);
    // Sets the state of the section from the object that the preferences hold under the key.
    HaylenResult (*apply)(void* self, HaylenString stored, HaylenError* error);
} HaylenStorageSettingsSectionTable;

// A store of the save slots of the app outside the device, such as the cloud saves of a platform or of a service, which a plugin adds to `haylen.storage.SaveBackends` and which the app pushes slots to and pulls them from. A slot travels as the bytes of its file, which hold its origin, its time and a checksum, so the backend stores them as they are. Each call answers once through its callback on the frame thread, and later than the call or within it.
typedef struct HaylenStorageSaveBackendTable {
    // Stores the bytes of a slot, replacing what the backend held under its name. A backend that gives the `version` of its downloads stores them only while it still holds the content that `expected` names, in one step, and otherwise answers the code `conflict` and stores nothing, so an upload never replaces what another device stored a moment before. A backend that gives no versions stores them always.
    HaylenResult (*uploadSlot)(void* self, HaylenString slot, HaylenBytes bytes, HaylenString expected, HaylenCallback done, HaylenError* error);
    // Reads the bytes of a slot.
    HaylenResult (*downloadSlot)(void* self, HaylenString slot, HaylenCallback done, HaylenError* error);
    // Removes a slot, which answers without a failure when the backend did not hold it.
    HaylenResult (*removeSlot)(void* self, HaylenString slot, HaylenCallback done, HaylenError* error);
    // Lists the slots that the backend holds.
    HaylenResult (*listSlots)(void* self, HaylenCallback done, HaylenError* error);
} HaylenStorageSaveBackendTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenStorageFilesTable`.
static const char HAYLEN_STORAGE_FILES_SERVICE[] = "haylen.storage.Files";

// The files that the app keeps for the person, private to the app and written whole, so a crash leaves the old file or the new one. The calls run one at a time on the I/O pool, in the order they were made, and answer through their callbacks on the frame thread. Paths are relative to the storage folder, with forward slashes.
typedef struct HaylenStorageFilesTable {
    // Reads a file.
    HaylenResult (*read)(void* self, HaylenString path, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Writes a file in place of the one that the path holds.
    HaylenResult (*write)(void* self, HaylenString path, HaylenBytes bytes, const HaylenStorageFilesWriteOptions* options, HaylenCallback answer, HaylenError* error);
    // Removes a file.
    HaylenResult (*remove)(void* self, HaylenString path, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Lists the files under a folder, at any depth.
    HaylenResult (*list)(void* self, HaylenString folder, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
} HaylenStorageFilesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenStorageSaveSlotsTable`.
static const char HAYLEN_STORAGE_SAVE_SLOTS_SERVICE[] = "haylen.storage.SaveSlots";

// The save slots of the app, each one a JSON value with a summary, a save version, an origin, a checksum and a backup, which the scripts of `haylen.storage` read and write too. The calls run with the operations of the storage on the I/O pool and answer through their callbacks on the frame thread.
typedef struct HaylenStorageSaveSlotsTable {
    // Writes a slot, which reaches the disk before the answer.
    HaylenResult (*write)(void* self, const HaylenStorageSaveSlotsSave* save, HaylenCallback answer, HaylenError* error);
    // Reads a slot.
    HaylenResult (*read)(void* self, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Removes a slot and its backup.
    HaylenResult (*remove)(void* self, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Lists the slots of the device.
    HaylenResult (*list)(void* self, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Reads the file of a slot as bytes, or its backup when the file is damaged, so a plugin moves the save to another device or shares it, and notes in the slot that this copy left the device. Only `importSlot` reads the bytes.
    HaylenResult (*exportSlot)(void* self, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Writes the bytes of `exportSlot` as a slot, which reaches the disk before the answer. Bytes that are no whole slot, such as a file that was cut short, leave the slot of the device as it was and answer with the failure.
    HaylenResult (*importSlot)(void* self, HaylenString slot, HaylenBytes bytes, uint32_t policy, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
} HaylenStorageSaveSlotsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenStorageFileCodecTable`.
static const char HAYLEN_STORAGE_FILE_CODEC_SERVICE[] = "haylen.storage.FileCodec";

// How the bytes of the files of the app reach the disk, such as a plugin that encrypts the saves. The storage encodes every file that it writes and decodes every file that it reads, the slots, the preferences and the resume state among them, while the files of an app group and those that a script writes through the module `fs` stay as they are. No plugin of the engine provides it, and the storage then writes the bytes as they are. An app that starts to use a codec finds the files of before, so `decode` returns bytes that it did not write as they came.
typedef struct HaylenStorageFileCodecTable {
    // Writes the bytes that the disk keeps for a file.
    HaylenResult (*encode)(void* self, HaylenString path, HaylenBytes bytes, HaylenSink output, HaylenError* error);
    // Writes the bytes that the app reads from a file. The error `invalid` says that the bytes are damaged, such as a file that somebody changed, so a save slot takes its backup. Every other error says that the codec cannot read now, such as before the system hands it its key, so the call that reads fails and a write of a save slot leaves its file as it is.
    HaylenResult (*decode)(void* self, HaylenString path, HaylenBytes bytes, HaylenSink output, HaylenError* error);
} HaylenStorageFileCodecTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenStoragePreferencesTable`.
static const char HAYLEN_STORAGE_PREFERENCES_SERVICE[] = "haylen.storage.Preferences";

// The preferences of the app, one JSON object whose keys are dotted paths into nested objects, such as `audio.volume.music`. Changes reach the disk when the app goes to the background and when it stops, on the I/O pool.
typedef struct HaylenStoragePreferencesTable {
    // Returns the JSON text of the value of a key, which is `null` for a key that the preferences do not hold.
    HaylenResult (*get)(void* self, HaylenString key, HaylenString* result, HaylenError* error);
    // Sets the value of a key, creating the objects of its path, or removes the key for `null`.
    HaylenResult (*set)(void* self, HaylenString key, HaylenString value, HaylenError* error);
    // Removes a key and answers whether the preferences held it.
    HaylenResult (*remove)(void* self, HaylenString key, bool* result, HaylenError* error);
    // Returns whether the preferences hold a key.
    HaylenResult (*has)(void* self, HaylenString key, bool* result, HaylenError* error);
    // Returns the JSON text of every preference, one object of nested objects.
    HaylenResult (*getValues)(void* self, HaylenString* result, HaylenError* error);
    // Removes every preference.
    HaylenResult (*clear)(void* self, HaylenError* error);
    // Returns whether the preferences changed since they last reached the disk, or their last write failed.
    bool (*isDirty)(void* self);
    // Writes the preferences to the disk at once and waits until they are durable, for a change that must survive a crash right after it.
    HaylenResult (*save)(void* self, HaylenError* error);
    // Reads the preferences from the disk again, dropping the changes that did not reach it, and fails for a damaged file, whose preferences start empty.
    HaylenResult (*load)(void* self, HaylenError* error);
} HaylenStoragePreferencesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenStorageSettingsSectionsTable`.
static const char HAYLEN_STORAGE_SETTINGS_SECTIONS_SERVICE[] = "haylen.storage.SettingsSections";

// The sections of the settings that subsystems and plugins keep in the preferences. Capturing the settings asks every section for its state, and applying them hands every section what the preferences hold under its key.
typedef struct HaylenStorageSettingsSectionsTable {
    // Adds a section under its key while its owner lasts.
    HaylenResult (*add)(void* self, HaylenString key, HaylenObject section, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a section, whose key the preferences keep with what it last captured.
    HaylenResult (*remove)(void* self, HaylenHandle section, HaylenError* error);
    // Stores the state of every section in the preferences under its key, which reach the disk on their next save. Every key is checked before any section runs, so a key that holds no object leaves the preferences as they were.
    HaylenResult (*capture)(void* self, HaylenError* error);
    // Hands every section what the preferences hold under its key, with the same check as `capture`.
    HaylenResult (*apply)(void* self, HaylenError* error);
} HaylenStorageSettingsSectionsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenStorageResumeStoreTable`.
static const char HAYLEN_STORAGE_RESUME_STORE_SERVICE[] = "haylen.storage.ResumeStore";

// The state that brings the app back where it was after the system ended it in the background, as mobile systems do to free memory, in named sections such as `app`, which the scripts keep, and `navigation`, which the navigation of the interface keeps. The built-in store writes each section to the user storage when the app goes to the background and removes it when the app comes back or stops, and keeps it across a restart, so only a launch after the system ended the app, or a restart, finds it. A plugin that provides this service keeps the state elsewhere, such as in the storage of a platform.
typedef struct HaylenStorageResumeStoreTable {
    // Keeps the state of a section for the next time the app goes to the background, or forgets it for an empty text.
    HaylenResult (*keep)(void* self, HaylenString section, HaylenString value, HaylenError* error);
    // Returns what the launch found of a section from the run before, which stays the same for the whole run.
    HaylenResult (*getRestored)(void* self, HaylenString section, HaylenStorageResumeStoreRestored* result, HaylenError* error);
} HaylenStorageResumeStoreTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenStorageSharedContainerTable`.
static const char HAYLEN_STORAGE_SHARED_CONTAINER_SERVICE[] = "haylen.storage.SharedContainer";

// The folders of the app groups, which the apps of one developer and their extensions, such as a widget, share, so each reads what the others wrote. The runtime of every platform provides it: the container of the application group on Apple platforms, a folder of the app that its own extensions and services share on Android, a folder of each group under the data folder of the user on Windows and Linux, which every app of the user that names the group shares, and a database of each group in the origin of the page on the web, which the apps of one site share.
typedef struct HaylenStorageSharedContainerTable {
    // Answers the folder of an app group, which the platform creates when it is missing. A platform that keeps the group from the app, such as an Apple app without the group among its application groups or a web page that did not load the database of the group, answers `denied` with the sentence that says what the app lacks, and a Mac app that no development team signed answers `unsupported`.
    HaylenResult (*getFolder)(void* self, HaylenString group, HaylenString* result, HaylenError* error);
    // Answers whether the app may use an app group, before anything asks for its folder: `granted`, or `unsupported` with what the project of the app lacks, such as a Mac app that no development team signed, which macOS keeps from every application group.
    // The pointer may be null. The app may use every group, and `getFolder` tells of one that the platform keeps from it.
    HaylenResult (*getAccess)(void* self, HaylenString group, HaylenPlatformAnswer* result, HaylenError* error);
} HaylenStorageSharedContainerTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenStorageSaveBackendsTable`.
static const char HAYLEN_STORAGE_SAVE_BACKENDS_SERVICE[] = "haylen.storage.SaveBackends";

// The stores of the save slots outside the device that plugins add by name, which the app names when it pushes and pulls its slots.
typedef struct HaylenStorageSaveBackendsTable {
    // Adds a backend under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject backend, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a backend, and a push or a pull that waits for its answer fails with a sentence that names the backend.
    HaylenResult (*remove)(void* self, HaylenHandle backend, HaylenError* error);
    // Finds a backend by its name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenStorageSaveBackendsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenStorageCloudSavesTable`.
static const char HAYLEN_STORAGE_CLOUD_SAVES_SERVICE[] = "haylen.storage.CloudSaves";

// Moves the save slots of the app between the device and the backends of `SaveBackends`, such as the cloud saves of a store. A copy takes the place of another one only when it goes on from it, so two devices that both played end in the state `conflict`, which changes nothing until `resolve` gets the choice of the player. Every call answers once through its callback on the frame thread, with the failure of the slot or of the backend. A backend that leaves before it answers fails the call.
typedef struct HaylenStorageCloudSavesTable {
    // Uploads a slot of the device to a backend when it goes on from the copy there, or answers `unchanged`, `behind` or `conflict` and uploads nothing. A slot that the device lacks answers with a failure.
    HaylenResult (*push)(void* self, HaylenString backend, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Downloads a slot from a backend and takes it when it goes on from the slot of the device, or answers `unchanged` or `conflict` and changes nothing. A backend that lacks the slot leaves the slot of the device as it is.
    HaylenResult (*pull)(void* self, HaylenString backend, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Settles a conflict by the choice of the player: the backend and then the device take the copy that stays, which goes on from both, so every other device takes it without asking. When one of the copies is no longer the one that the player saw, it writes nothing and answers how they stand now.
    HaylenResult (*resolve)(void* self, HaylenString backend, const HaylenStorageCloudSavesResolution* resolution, HaylenCallback answer, HaylenError* error);
    // Reads the data of a slot in a backend without changing the slot of the device, such as to show or to merge the two copies of a conflict.
    HaylenResult (*readRemote)(void* self, HaylenString backend, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Lists the slots that a backend holds.
    HaylenResult (*list)(void* self, HaylenString backend, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
    // Removes a slot from a backend and keeps the slot of the device.
    HaylenResult (*remove)(void* self, HaylenString backend, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error);
} HaylenStorageCloudSavesTable;

#ifdef __cplusplus
}
#endif
