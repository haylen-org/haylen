// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `7e2f57c676d536b54683f2738499e27de95128b61197ed4e12412da1f3ed88f1`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The files of glTF that the engine reads: the extensions of the format that a plugin reads itself, such as the compression of a studio, with the readers that turn their data into the values that the document of a file holds.

// One attribute of the vertices of a primitive.
typedef struct HaylenGltfExtensionDocument3DAttribute {
    HaylenStruct header;
    HaylenString name;
    uint64_t accessor;
} HaylenGltfExtensionDocument3DAttribute;

// The id of the type of `HaylenGltfExtensionDocument3DAttribute`, the hash of `haylen.gltf.ExtensionDocument3D.Attribute`.
static const uint64_t HAYLEN_GLTF_EXTENSION_DOCUMENT3D_ATTRIBUTE_TYPE = 0x1AF4C01E5D9EFBF0ULL;

// What an accessor holds, as the file declares it.
typedef struct HaylenGltfExtensionDocument3DAccessor {
    HaylenStruct header;
    uint32_t componentType;
    HaylenString type;
    uint32_t components;
    bool normalized;
    uint64_t count;
    int64_t bufferView;
    uint64_t byteOffset;
} HaylenGltfExtensionDocument3DAccessor;

// The id of the type of `HaylenGltfExtensionDocument3DAccessor`, the hash of `haylen.gltf.ExtensionDocument3D.Accessor`.
static const uint64_t HAYLEN_GLTF_EXTENSION_DOCUMENT3D_ACCESSOR_TYPE = 0xC58FEAECBB2789BFULL;

// One use of the extension by an object of the file.
typedef struct HaylenGltfExtensionReader3DUse {
    HaylenStruct header;
    HaylenString extension;
    HaylenString pointer;
    HaylenVariant data;
} HaylenGltfExtensionReader3DUse;

// The id of the type of `HaylenGltfExtensionReader3DUse`, the hash of `haylen.gltf.ExtensionReader3D.Use`.
static const uint64_t HAYLEN_GLTF_EXTENSION_READER3D_USE_TYPE = 0x643FCE44509650E1ULL;

// The document of a file while a reader reads one use of its extension, which the reader reads the packed bytes and the accessors from and hands what it unpacked. It is valid during the call that received it, on the thread of that call alone.
typedef struct HaylenGltfExtensionDocument3DTable {
    // Returns the file as the messages about it name it, such as `models/ship.glb`.
    HaylenString (*getFile)(void* self);
    // Returns the bytes of a buffer view, which stay valid until the reader returns.
    HaylenResult (*getBytes)(void* self, uint64_t bufferView, HaylenBytes* result, HaylenError* error);
    // Returns what an accessor holds.
    HaylenResult (*getAccessor)(void* self, uint64_t accessor, HaylenGltfExtensionDocument3DAccessor* result, HaylenError* error);
    // Returns the accessor of the indices of a primitive.
    HaylenResult (*getIndices)(void* self, uint64_t mesh, uint64_t primitive, int64_t* result, HaylenError* error);
    // Writes the attributes of a primitive into the sink.
    HaylenResult (*listAttributes)(void* self, uint64_t mesh, uint64_t primitive, HaylenSink attributes, HaylenError* error);
    // Reads the elements of an accessor into the view as 32-bit floats, across the stride of its bytes and with normalized integers as the numbers they stand for.
    HaylenResult (*readFloats)(void* self, uint64_t accessor, varn_dataview* target, HaylenError* error);
    // Adds a copy of the bytes that the reader unpacked to the document and returns the buffer view that holds them, failing with `failed` for more bytes than the reads of the file allow, `maxBufferBytes` for all of its buffers together.
    HaylenResult (*addBufferView)(void* self, HaylenBytes bytes, uint32_t byteStride, uint64_t* result, HaylenError* error);
    // Gives an accessor the bytes of a buffer view, in place of the bytes that it had, failing with `failed` where its elements do not fit in the view.
    HaylenResult (*setAccessorView)(void* self, uint64_t accessor, uint64_t bufferView, uint64_t byteOffset, HaylenError* error);
    // Puts a value in the place of the data of the extension that the reader reads, which the app, the physics and the writer of files then find in the document.
    HaylenResult (*setData)(void* self, HaylenVariant data, HaylenError* error);
} HaylenGltfExtensionDocument3DTable;

// Reads the data of an extension of glTF in every file that uses it, before the engine checks the data of the accessors, so what the reader unpacks is checked like the data of the file. Several files read at once call it from several threads, so it keeps no state of a file.
typedef struct HaylenGltfExtensionReader3DTable {
    // Reads one use of the extension. A reader that fails fails the read of the file, whose error names the file, the extension and the object and carries the sentence of the reader.
    HaylenResult (*read)(void* self, const HaylenGltfExtensionReader3DUse* use, HaylenObject document, HaylenError* error);
} HaylenGltfExtensionReader3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGltfExtensions3DTable`.
static const char HAYLEN_GLTF_EXTENSIONS3D_SERVICE[] = "haylen.gltf.Extensions3D";

// The extensions of glTF that plugins and the app read themselves, besides those that the engine knows. A file that requires one of them reads instead of failing, through `haylen.gltf`, as the mesh of an emitter of particles and as a model from bytes in memory.
typedef struct HaylenGltfExtensions3DTable {
    // Adds an extension until its owner ends or it is removed. A file that was opened before keeps the extensions of that moment.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject reader, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes an extension, so a file that requires it fails again.
    HaylenResult (*remove)(void* self, HaylenHandle extension, HaylenError* error);
} HaylenGltfExtensions3DTable;

#ifdef __cplusplus
}
#endif
