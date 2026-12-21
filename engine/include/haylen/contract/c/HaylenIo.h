// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `7e03a019c4d99b319ac9a30a2ebc9a5c904ed051459e68dbee6c09378ce191ab`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The files of the package of the app, which plugins read in ranges, so a file of any size streams in bounded memory, and the packages that plugins mount over it.

// A file of a package that a listing writes.
typedef struct HaylenIoPackageFile {
    HaylenStruct header;
    HaylenString path;
} HaylenIoPackageFile;

// The id of the type of `HaylenIoPackageFile`, the hash of `haylen.io.Package.File`.
static const uint64_t HAYLEN_IO_PACKAGE_FILE_TYPE = 0xA59E5137AD5FAFD8ULL;

// The files of a package, such as a package that a plugin mounts over the package of the app, which every thread lists and opens by their paths relative to the root of the package, with forward slashes. The engine lets the package go once with `release`, and no call reaches it after that.
typedef struct HaylenIoPackageTable {
    // Writes every file under a folder, at any depth, in the order of their paths, or none for a folder that the package does not hold.
    HaylenResult (*list)(void* self, HaylenString directory, HaylenSink files, HaylenError* error);
    // Answers whether the package holds a file at the path.
    HaylenResult (*exists)(void* self, HaylenString path, bool* result, HaylenError* error);
    // Answers the size of a file.
    HaylenResult (*getSize)(void* self, HaylenString path, uint64_t* result, HaylenError* error);
    // Opens a file for reads in ranges, so a file of any size streams in bounded memory.
    HaylenResult (*open)(void* self, HaylenString path, HaylenObject* result, HaylenError* error);
    // Lets the package go once its mount ended and no read reaches it anymore. The readers that it opened stay valid until each one is released.
    void (*release)(void* self);
} HaylenIoPackageTable;

// A file of the package, opened for reads in ranges from any thread, such as the video file that a decoder of the platform reads. The one who receives a reader lets it go once with `release`, and no call reaches it after that.
typedef struct HaylenIoPackageReaderTable {
    // Answers the size of the file.
    uint64_t (*getSize)(void* self);
    // Reads the bytes of the file at an offset into the memory of a data view, as many as the view holds, and fewer only at the end of the file.
    HaylenResult (*read)(void* self, uint64_t offset, varn_dataview* target, uint64_t* result, HaylenError* error);
    // Lets the reader go, which closes the file once nothing else reads it.
    void (*release)(void* self);
} HaylenIoPackageReaderTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenIoMountsTable`.
static const char HAYLEN_IO_MOUNTS_SERVICE[] = "haylen.io.Mounts";

// The packages that plugins mount over the package of the app, such as a mod or the content that a user made, whose files cover the files of the same paths in the package of the app and in the packages mounted before them. A mount covers the files that the app reads after it, so an asset that already loaded keeps what it read.
typedef struct HaylenIoMountsTable {
    // Mounts a package over the package of the app and the packages mounted before it, under an owner whose end removes the mount.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject package, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a mount, so the files of its package no longer cover others.
    HaylenResult (*remove)(void* self, HaylenHandle mount, HaylenError* error);
} HaylenIoMountsTable;

#ifdef __cplusplus
}
#endif
