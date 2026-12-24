// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `9694532e846f840d743ae91469651e8f381e135d08c7eb1b6fb63dd7670a84ee`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The files of the package of the app, which plugins read in ranges, so a file of any size streams in bounded memory, the packages that plugins mount over it and the file systems that plugins mount by scheme.

// A file of a package that a listing writes.
typedef struct HaylenIoPackageFile {
    HaylenStruct header;
    HaylenString path;
} HaylenIoPackageFile;

// The id of the type of `HaylenIoPackageFile`, the hash of `haylen.io.Package.File`.
static const uint64_t HAYLEN_IO_PACKAGE_FILE_TYPE = 0xA59E5137AD5FAFD8ULL;

// The files of a package, such as a package that a plugin mounts over the package of the app, which every thread lists and opens by their paths relative to the root of the package, with forward slashes, or the files of a file system that a plugin mounts by scheme, which every thread opens by their addresses, such as `content://media/external/images/12`. The engine lets the package go once with `release`, and no call reaches it after that.
typedef struct HaylenIoPackageTable {
    // Writes every file under a folder, at any depth, in the order of their paths, or none for a folder that the package does not hold.
    HaylenResult (*list)(void* self, HaylenString directory, HaylenSink files, HaylenError* error);
    // Answers whether the package holds a file at the path.
    HaylenResult (*exists)(void* self, HaylenString path, bool* result, HaylenError* error);
    // Answers the size of a file. A file system that cannot wait for the answer of its source, such as a server seen from a page, fails with `waiting` until the answer arrived.
    HaylenResult (*getSize)(void* self, HaylenString path, uint64_t* result, HaylenError* error);
    // Opens a file for reads in ranges, so a file of any size streams in bounded memory. A file system that cannot wait for the answer of its source, such as a server seen from a page, fails with `waiting` until the answer arrived, and the caller opens the file again in a later frame.
    HaylenResult (*open)(void* self, HaylenString path, HaylenObject* result, HaylenError* error);
    // Lets the package go once its mount ended and no read reaches it anymore. The readers that it opened stay valid until each one is released.
    void (*release)(void* self);
} HaylenIoPackageTable;

// A file of the package, opened for reads in ranges from any thread, such as the video file that a decoder of the platform reads. The one who receives a reader lets it go once with `release`, and no call reaches it after that.
typedef struct HaylenIoPackageReaderTable {
    // Answers the size of the file.
    uint64_t (*getSize)(void* self);
    // Reads the bytes of the file at an offset into the memory of a data view, as many as the view holds, and fewer only at the end of the file. A reader that cannot wait for its bytes, such as a file of the network on a page, fails with `waiting` for bytes that have not arrived, and the caller reads again once `isWaiting` answers false for the offset.
    HaylenResult (*read)(void* self, uint64_t offset, varn_dataview* target, uint64_t* result, HaylenError* error);
    // Answers whether some of the 64 KiB after an offset, up to the end of the file, have not arrived yet, such as the bytes of a file of the network, and starts bringing them, so a reader that must never wait, such as the decoder of a voice, reads at most that much at once and only once it is there. A file whose bytes are always there answers false.
    bool (*isWaiting)(void* self, uint64_t offset);
    // Lets the reader go, which closes the file once nothing else reads it.
    void (*release)(void* self);
} HaylenIoPackageReaderTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenIoFilesTable`.
static const char HAYLEN_IO_FILES_SERVICE[] = "haylen.io.Files";

// The files of the app that plays, with the packages that plugins mount over it and the file systems of each scheme, which plugins and language runtimes read in ranges from any thread, so a file of any size streams in bounded memory, such as the bank of a sound engine or the next source of a language. The content of a protected release arrives as it was before the release protected it.
typedef struct HaylenIoFilesTable {
    // Answers whether the app holds an asset, or fails with `invalid` for a path that names none.
    HaylenResult (*exists)(void* self, HaylenString path, bool* result, HaylenError* error);
    // Answers the size of an asset. A file system that cannot wait for the answer of its source, such as a server seen from a page, fails with `waiting` until the answer arrived.
    HaylenResult (*getSize)(void* self, HaylenString path, uint64_t* result, HaylenError* error);
    // Opens an asset for reads in ranges. An asset that the delivery rules left on the content server fails with `failed` until a load or a preload brought it, and a file system that cannot wait for the answer of its source fails with `waiting` until the answer arrived.
    HaylenResult (*open)(void* self, HaylenString path, HaylenObject* result, HaylenError* error);
    // Writes every asset under a folder, at any depth, in the order of their paths, or none for a folder that the app does not hold.
    HaylenResult (*list)(void* self, HaylenString folder, HaylenSink files, HaylenError* error);
    // Returns the whole package of the app with its mounts, whose files go by their paths from the root of the package, such as `source/tiny/enemies.tiny` for a source that the runtime of a language loads.
    HaylenResult (*getPackage)(void* self, HaylenObject* result, HaylenError* error);
} HaylenIoFilesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenIoMountsTable`.
static const char HAYLEN_IO_MOUNTS_SERVICE[] = "haylen.io.Mounts";

// The packages that plugins mount over the package of the app, such as a mod or the content that a user made, each one a package that the plugin writes or a folder or a zip file of the disk, whose files cover the files of the same paths in the package of the app and in the packages mounted before them. A mount covers the files that the app reads after it, so an asset that already loaded keeps what it read.
typedef struct HaylenIoMountsTable {
    // Mounts a package over the package of the app and the packages mounted before it, under an owner whose end removes the mount.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject package, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Mounts a folder or a zip file of the disk, such as a mod that a store installed, as `add` mounts the package of a plugin, over the package of the app and the packages mounted before it. The files keep their paths from the root of the package, such as `content/textures/hero.png`. A path that leaves the folder and a link that leads out of it name no file, so a mod reads nothing of the machine besides its own files.
    HaylenResult (*addPath)(void* self, HaylenString path, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a mount, so the files of its package no longer cover others.
    HaylenResult (*remove)(void* self, HaylenHandle mount, HaylenError* error);
} HaylenIoMountsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenIoFileSystemsTable`.
static const char HAYLEN_IO_FILE_SYSTEMS_SERVICE[] = "haylen.io.FileSystems";

// The file systems that plugins mount by scheme, each of which reads the files of the addresses of its scheme, as the engine reads `http`, `https` and, for the files that the app keeps, `storage`, such as a file that the person picked on Android by its `content://` address, a file of Apple platforms that a security-scoped URL opens or a file handle of the browser. An asset and every read of the files of the app take such an address in place of a path, and the engine hands the address to the file system as it is, which streams its bytes without a copy of the whole file.
typedef struct HaylenIoFileSystemsTable {
    // Mounts a file system for the addresses of a scheme that no other file system reads, under an owner whose end removes it. A scheme that another one reads fails with `invalid` and the name of the one that holds it.
    HaylenResult (*add)(void* self, HaylenString scheme, HaylenString name, HaylenObject fileSystem, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a file system, so no file system reads the addresses of its scheme.
    HaylenResult (*remove)(void* self, HaylenHandle fileSystem, HaylenError* error);
} HaylenIoFileSystemsTable;

#ifdef __cplusplus
}
#endif
