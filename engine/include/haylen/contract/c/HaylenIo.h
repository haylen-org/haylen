// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `47f19c339c8ab23db9a1d3b4c30a0990f9522d1dc8009e9a2c8b7f501c44fd30`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The files of the package of the app, which plugins read in ranges, so a file of any size streams in bounded memory.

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
