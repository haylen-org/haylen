// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `ea3ae9d0d3ca403c09daa8bed6a8d032be7b0d3510d9ae3ea4cf2c7a99c49955`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The translated text of the app, which the built-in plugin `haylen.localization` provides: the catalog of the languages that the package and the app add, whose current language follows the languages of the system until the app picks one, and the sources of catalogs that plugins add, such as a service that updates the texts of the app without a release.

// The current language changed, because the app picked one, the languages of the system changed, the fallback changed or the app added a language that matches better. It arrives at the start of the frame after the change.
typedef struct HaylenLocalizationCatalogsLanguageChanged {
    HaylenStruct header;
    HaylenString language;
    HaylenString previous;
} HaylenLocalizationCatalogsLanguageChanged;

// The id of the type of `HaylenLocalizationCatalogsLanguageChanged`, the hash of `haylen.localization.Catalogs.LanguageChanged`.
static const uint64_t HAYLEN_LOCALIZATION_CATALOGS_LANGUAGE_CHANGED_TYPE = 0xCF972D87DE70FA63ULL;

// The name of the type of `HaylenLocalizationCatalogsLanguageChanged` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_LOCALIZATION_CATALOGS_LANGUAGE_CHANGED_NAME[] = "LanguageChanged";

// A source of texts that a plugin adds to the catalog, such as one that downloads the texts of each language from a server. The texts of a source lie over the texts of the package, key by key, and the texts of a source added later lie over those of a source added before it.
typedef struct HaylenLocalizationCatalogSourceTable {
    // Asks the source for the texts of a language, once a language becomes the current or the fallback language for the first time since the source was added. The source answers with `CatalogSources.deliver`, at once or later, and delivers again whenever its texts change.
    HaylenResult (*load)(void* self, HaylenString language, HaylenError* error);
} HaylenLocalizationCatalogSourceTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenLocalizationCatalogsTable`.
static const char HAYLEN_LOCALIZATION_CATALOGS_SERVICE[] = "haylen.localization.Catalogs";

// The catalog of one engine, whose texts the interface of the app and the scripts read in the current language. Keys missing from the current language come from the fallback language, and keys missing from both come back unchanged so the gap shows on screen.
typedef struct HaylenLocalizationCatalogsTable {
    // Returns the current language, which is empty until a language is added.
    HaylenString (*getLanguage)(void* self);
    // Returns the fallback language, whose texts fill the keys that the current language lacks.
    HaylenString (*getFallback)(void* self);
    // Picks the language of the app, which stays picked while languages are added, so the current language is the added one closest to it, or the fallback language when none is close.
    HaylenResult (*setLanguage)(void* self, HaylenString language, HaylenError* error);
    // Lets the current language follow the languages that the person prefers on the system again.
    void (*followSystem)(void* self);
    // Returns whether the current or the fallback language holds a text for the key.
    bool (*has)(void* self, HaylenString key);
    // Returns the text of the key in the current language with its placeholders filled: `{name}` takes the argument of the name, a `count` argument picks the plural form and `{{` and `}}` give single braces. The text stays valid until the next call of the service.
    HaylenResult (*getText)(void* self, HaylenString key, HaylenVariant arguments, HaylenString* result, HaylenError* error);
} HaylenLocalizationCatalogsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenLocalizationCatalogSourcesTable`.
static const char HAYLEN_LOCALIZATION_CATALOG_SOURCES_SERVICE[] = "haylen.localization.CatalogSources";

// The sources of texts that plugins add to the catalog, whose texts lie over the texts of the package while their owners last.
typedef struct HaylenLocalizationCatalogSourcesTable {
    // Adds a source under an owner, whose end removes the source with its texts. The engine asks the source for the current and the fallback language at once.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a source with its texts, so the texts under them show again.
    HaylenResult (*remove)(void* self, HaylenHandle source, HaylenError* error);
    // Hands the catalog the texts of a language from a source, which replace what the source delivered for that language before. The texts are read as a language file of the package is read, and they show from the next frame when the language is the current or the fallback language, while the texts of any other language wait until it becomes one.
    HaylenResult (*deliver)(void* self, HaylenHandle source, HaylenString language, HaylenString texts, HaylenError* error);
} HaylenLocalizationCatalogSourcesTable;

#ifdef __cplusplus
}
#endif
