// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `1b18248dc1cf5d5016cb55ab13803df357e062e426a2cae69e9358489f9d642c`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The protected releases of apps, whose content keys plugins of the process give next to the keys that the bootstrap of a release build compiles in.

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

// The qualified name by which plugins provide and require the service whose table is `HaylenContentKeyProvidersTable`.
static const char HAYLEN_CONTENT_KEY_PROVIDERS_SERVICE[] = "haylen.content.KeyProviders";

// The providers of content keys that plugins of the process add, which every protected release of the process asks after the keys that the bootstrap of the release build compiles in, so a plugin of the process that starts before the first app gives the keys that open its release.
typedef struct HaylenContentKeyProvidersTable {
    // Adds a provider of content keys after the bootstrap and the providers added before it, under an owner whose end removes it.
    HaylenResult (*add)(void* self, HaylenObject provider, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a provider of content keys, so the releases that open from then on no longer ask it.
    HaylenResult (*remove)(void* self, HaylenHandle provider, HaylenError* error);
} HaylenContentKeyProvidersTable;

#ifdef __cplusplus
}
#endif
