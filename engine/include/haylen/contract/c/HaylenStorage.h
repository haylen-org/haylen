// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `8e6280b9f143c10494055535727b2d812b8ceaa1ce6828f6b864bd369ef442e9`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The files that the app keeps for the person, which the built-in plugin `haylen.storage` provides: the preferences of the app, the sections of the settings that subsystems and plugins keep in them, and the resume state, which brings the app back where it was after the system ended it in the background.

// What the launch found of a section from the run before.
typedef struct HaylenStorageResumeStoreRestored {
    HaylenStruct header;
    HaylenString value;
    double age;
} HaylenStorageResumeStoreRestored;

// The id of the type of `HaylenStorageResumeStoreRestored`, the hash of `haylen.storage.ResumeStore.Restored`.
static const uint64_t HAYLEN_STORAGE_RESUME_STORE_RESTORED_TYPE = 0x72E264001C8435D7ULL;

// A section of the settings that a subsystem or a plugin keeps for the person in the preferences of the app, under one key, such as the volumes of the audio buses. The section turns its state into JSON and back itself, so the storage knows nothing of it.
typedef struct HaylenStorageSettingsSectionTable {
    // Returns the JSON text of the object that the preferences hold under the key, an empty object when they hold none, with the state of the section written into it. Keys that the section does not own stay as they are, since the app may keep its own keys there.
    HaylenResult (*capture)(void* self, HaylenString stored, HaylenString* result, HaylenError* error);
    // Sets the state of the section from the object that the preferences hold under the key.
    HaylenResult (*apply)(void* self, HaylenString stored, HaylenError* error);
} HaylenStorageSettingsSectionTable;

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
    // Adds a section under a key of the preferences while its owner lasts.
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
    // Answers the folder of an app group, which the platform creates when it is missing. A platform that keeps the group from the app, such as an Apple app without the group among its application groups or a web page that did not load the database of the group, answers `denied` with the sentence that says what the app lacks.
    HaylenResult (*getFolder)(void* self, HaylenString group, HaylenString* result, HaylenError* error);
} HaylenStorageSharedContainerTable;

#ifdef __cplusplus
}
#endif
