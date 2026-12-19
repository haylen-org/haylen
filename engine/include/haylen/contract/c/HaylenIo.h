// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `48271243f36d38db4881443f8e2cae0c45d6bd67c69cb300379fa0bbc5c7129b`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The files of the package of the app, which plugins read in ranges, so a file of any size streams in bounded memory.

// A file of a package that a listing writes.
typedef struct HaylenIoPackageFile {
    HaylenStruct header;
    HaylenString path;
} HaylenIoPackageFile;

// The id of the type of `HaylenIoPackageFile`, the hash of `haylen.io.Package.File`.
static const uint64_t HAYLEN_IO_PACKAGE_FILE_TYPE = 0xA59E5137AD5FAFD8ULL;

// The files of a package, such as the package of the app or a package that a plugin mounts, which every thread lists and opens by their paths relative to the root of the package, with forward slashes.
typedef struct HaylenIoPackageTable {
    // Writes every file under a folder, at any depth, in the order of their paths, or none for a folder that the package does not hold.
    HaylenResult (*list)(void* self, HaylenString directory, HaylenSink files, HaylenError* error);
    // Answers whether the package holds a file at the path.
    HaylenResult (*exists)(void* self, HaylenString path, bool* result, HaylenError* error);
    // Answers the size of a file.
    HaylenResult (*getSize)(void* self, HaylenString path, uint64_t* result, HaylenError* error);
    // Opens a file for reads in ranges, so a file of any size streams in bounded memory.
    HaylenResult (*open)(void* self, HaylenString path, HaylenObject* result, HaylenError* error);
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

#ifdef __cplusplus
}
#endif
