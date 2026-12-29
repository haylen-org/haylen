// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `c5786b5bd8c39ae992ced1ffed41955a27b393fb49ddcc3a6e1e79e06a2eab61`.
#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The translated text of the app, which the built-in plugin `haylen.localization` provides: the catalog of the languages that the package and the app add, whose current language follows the languages of the system until the app picks one, and the sources of catalogs that plugins add, such as a service that updates the texts of the app without a release, the plural rules that plugins add for languages, and the formatter of numbers, dates and lists that each platform provides from its system.

// A plural category of the Unicode plural rules, which names a form of a text.
enum HaylenLocalizationPluralRuleCategory { HAYLEN_LOCALIZATION_PLURAL_RULE_CATEGORY_ZERO = 0, HAYLEN_LOCALIZATION_PLURAL_RULE_CATEGORY_ONE = 1, HAYLEN_LOCALIZATION_PLURAL_RULE_CATEGORY_TWO = 2, HAYLEN_LOCALIZATION_PLURAL_RULE_CATEGORY_FEW = 3, HAYLEN_LOCALIZATION_PLURAL_RULE_CATEGORY_MANY = 4, HAYLEN_LOCALIZATION_PLURAL_RULE_CATEGORY_OTHER = 5 };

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

// How a number is written.
enum HaylenLocalizationFormatterNumberStyle { HAYLEN_LOCALIZATION_FORMATTER_NUMBER_STYLE_DECIMAL = 0, HAYLEN_LOCALIZATION_FORMATTER_NUMBER_STYLE_PERCENT = 1, HAYLEN_LOCALIZATION_FORMATTER_NUMBER_STYLE_CURRENCY = 2, HAYLEN_LOCALIZATION_FORMATTER_NUMBER_STYLE_COMPACT = 3 };

// Which parts of a moment are written.
enum HaylenLocalizationFormatterDateParts { HAYLEN_LOCALIZATION_FORMATTER_DATE_PARTS_DATE = 0, HAYLEN_LOCALIZATION_FORMATTER_DATE_PARTS_TIME = 1, HAYLEN_LOCALIZATION_FORMATTER_DATE_PARTS_DATE_AND_TIME = 2 };

// How a date is written.
enum HaylenLocalizationFormatterDateStyle { HAYLEN_LOCALIZATION_FORMATTER_DATE_STYLE_SHORT = 0, HAYLEN_LOCALIZATION_FORMATTER_DATE_STYLE_MEDIUM = 1, HAYLEN_LOCALIZATION_FORMATTER_DATE_STYLE_LONG = 2, HAYLEN_LOCALIZATION_FORMATTER_DATE_STYLE_FULL = 3, HAYLEN_LOCALIZATION_FORMATTER_DATE_STYLE_MONTH = 4 };

// The time zone that a moment is written in.
enum HaylenLocalizationFormatterTimeZone { HAYLEN_LOCALIZATION_FORMATTER_TIME_ZONE_DEVICE = 0, HAYLEN_LOCALIZATION_FORMATTER_TIME_ZONE_OFFSET = 1 };

// How the items of a list join.
enum HaylenLocalizationFormatterListType { HAYLEN_LOCALIZATION_FORMATTER_LIST_TYPE_AND = 0, HAYLEN_LOCALIZATION_FORMATTER_LIST_TYPE_OR = 1 };

// A day of the week.
enum HaylenLocalizationFormatterWeekday { HAYLEN_LOCALIZATION_FORMATTER_WEEKDAY_SUNDAY = 0, HAYLEN_LOCALIZATION_FORMATTER_WEEKDAY_MONDAY = 1, HAYLEN_LOCALIZATION_FORMATTER_WEEKDAY_TUESDAY = 2, HAYLEN_LOCALIZATION_FORMATTER_WEEKDAY_WEDNESDAY = 3, HAYLEN_LOCALIZATION_FORMATTER_WEEKDAY_THURSDAY = 4, HAYLEN_LOCALIZATION_FORMATTER_WEEKDAY_FRIDAY = 5, HAYLEN_LOCALIZATION_FORMATTER_WEEKDAY_SATURDAY = 6 };

// How long a name is.
enum HaylenLocalizationFormatterWidth { HAYLEN_LOCALIZATION_FORMATTER_WIDTH_SHORT = 0, HAYLEN_LOCALIZATION_FORMATTER_WIDTH_LONG = 1 };

// How the clock of a language counts the hours.
enum HaylenLocalizationFormatterHourCycle { HAYLEN_LOCALIZATION_FORMATTER_HOUR_CYCLE_H12 = 0, HAYLEN_LOCALIZATION_FORMATTER_HOUR_CYCLE_H23 = 1 };

// A half of the day on a clock of twelve hours.
enum HaylenLocalizationFormatterDayPeriod { HAYLEN_LOCALIZATION_FORMATTER_DAY_PERIOD_AM = 0, HAYLEN_LOCALIZATION_FORMATTER_DAY_PERIOD_PM = 1 };

// How `formatNumber` writes a number.
typedef struct HaylenLocalizationFormatterNumberOptions {
    HaylenStruct header;
    uint32_t style;
    bool hasMinimumFractionDigits;
    uint32_t minimumFractionDigits;
    bool hasMaximumFractionDigits;
    uint32_t maximumFractionDigits;
    HaylenString currency;
    bool grouping;
} HaylenLocalizationFormatterNumberOptions;

// The id of the type of `HaylenLocalizationFormatterNumberOptions`, the hash of `haylen.localization.Formatter.NumberOptions`.
static const uint64_t HAYLEN_LOCALIZATION_FORMATTER_NUMBER_OPTIONS_TYPE = 0x97EAC92BD042CA0CULL;

// How `formatDate` writes a moment.
typedef struct HaylenLocalizationFormatterDateOptions {
    HaylenStruct header;
    uint32_t parts;
    uint32_t date;
    uint32_t timeZone;
    int32_t offsetMinutes;
} HaylenLocalizationFormatterDateOptions;

// The id of the type of `HaylenLocalizationFormatterDateOptions`, the hash of `haylen.localization.Formatter.DateOptions`.
static const uint64_t HAYLEN_LOCALIZATION_FORMATTER_DATE_OPTIONS_TYPE = 0x5873B0BD097D67A3ULL;

// The facts of the Gregorian calendar of a language.
typedef struct HaylenLocalizationFormatterCalendar {
    HaylenStruct header;
    uint32_t firstDay;
    uint32_t hourCycle;
} HaylenLocalizationFormatterCalendar;

// The id of the type of `HaylenLocalizationFormatterCalendar`, the hash of `haylen.localization.Formatter.Calendar`.
static const uint64_t HAYLEN_LOCALIZATION_FORMATTER_CALENDAR_TYPE = 0x39CCB4B9B0C67EE1ULL;

// A source of texts that a plugin adds to the catalog, such as one that downloads the texts of each language from a server. The texts of a source lie over the texts of the package, key by key, and the texts of a source added later lie over those of a source added before it.
typedef struct HaylenLocalizationCatalogSourceTable {
    // Asks the source for the texts of a language, once a language becomes the current or the fallback language for the first time since the source was added. The source answers with `CatalogSources.deliver`, at once or later, and delivers again whenever its texts change.
    HaylenResult (*load)(void* self, HaylenString language, HaylenError* error);
} HaylenLocalizationCatalogSourceTable;

// The plural rules of a language that a plugin or a script adds, which pick the plural category of a count, such as the rules of a language that the engine has no rules for or of a language that a game invents for its world. The catalog asks the rules for every text of a plural form in their language.
typedef struct HaylenLocalizationPluralRuleTable {
    // Picks the plural category of a count of things, as in `3 apples`.
    HaylenResult (*select)(void* self, double count, uint32_t* result, HaylenError* error);
    // Picks the plural category of a rank, as in `3rd`, which is `other` for every rank of a language without ordinal forms.
    HaylenResult (*selectOrdinal)(void* self, double count, uint32_t* result, HaylenError* error);
} HaylenLocalizationPluralRuleTable;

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
    // Returns whether the current language follows the languages of the system, which it does until the app picks one.
    bool (*isFollowingSystem)(void* self);
    // Picks the fallback language, whose texts fill the keys that the current language lacks, among the added languages.
    HaylenResult (*setFallback)(void* self, HaylenString language, HaylenError* error);
    // Adds the texts of a language, which lie over the texts that it already has, key by key, until the owner ends or they are removed, when the texts under them show again. Nested maps become dotted keys, a map whose keys are only plural categories, always with `other`, is a plural form, and the entry `@direction` declares the direction of the language, `leftToRight` or `rightToLeft`. The first language added is the fallback language until the app picks another, and a language leaves the catalog with the last of its texts.
    HaylenResult (*addTexts)(void* self, HaylenString language, HaylenVariant texts, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes the texts that `addTexts` added.
    HaylenResult (*removeTexts)(void* self, HaylenHandle texts, HaylenError* error);
    // Counts the added languages.
    uint32_t (*getLanguageCount)(void* self);
    // Returns an added language by its place in the order the languages were first added.
    HaylenResult (*getLanguageAt)(void* self, uint32_t index, HaylenString* result, HaylenError* error);
    // Returns the added language closest to a language tag: the tag itself, then the tag without its last subtag, again and again, then the first added language of the same language whose script agrees.
    HaylenResult (*findBestMatch)(void* self, HaylenString tag, HaylenString* result, HaylenError* error);
    // Returns whether an added language writes from right to left, as its texts declare.
    HaylenResult (*isRightToLeft)(void* self, HaylenString language, bool* result, HaylenError* error);
    // Returns the plural category of a count of things in a language, by the plural rules that plugins added for the language or a language above it, such as `pt` for `pt-BR`, and by the rules of the engine otherwise, as the plural forms of the texts pick it.
    HaylenResult (*selectPlural)(void* self, HaylenString language, double count, uint32_t* result, HaylenError* error);
    // Returns the plural category of a rank in a language, as `selectPlural` does for a count.
    HaylenResult (*selectOrdinal)(void* self, HaylenString language, double count, uint32_t* result, HaylenError* error);
    // Turns every text into a pseudo translation while it is on: accented letters, a third longer and between guillemets, with the placeholders and the tags of rich text kept, so text that overflows its space, that a font cannot draw or that skipped the catalog shows without translating the app.
    void (*setPseudo)(void* self, bool value);
    // Returns whether the texts show as a pseudo translation.
    bool (*isPseudo)(void* self);
    // Returns a number that grows whenever a text that `getText` answers may change: the language, the fallback, the pseudo translation or the texts of a language changed. The interface of the app keeps each text it translated until the number grows.
    uint64_t (*getRevision)(void* self);
    // Returns whether the current or the fallback language holds a text for the key.
    bool (*has)(void* self, HaylenString key);
    // Returns the text of the key in the current language with its placeholders filled: `{name}` takes the argument of the name, a `count` argument picks the plural form and `{{` and `}}` give single braces. The text stays valid until the next call of the service. Fails with `failed` when the plural rules that a plugin added fail.
    HaylenResult (*getText)(void* self, HaylenString key, HaylenVariant arguments, HaylenString* result, HaylenError* error);
    // Returns the path of an asset in the current language: the file under `i18n/<language>/` of the content, then under its shorter tags, such as `i18n/pt/voice/intro.ogg` for `pt-BR`, or the path itself when no language has a file of its own. The path stays valid until the next call of the service.
    HaylenResult (*getAssetPath)(void* self, HaylenString path, HaylenString* result, HaylenError* error);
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

// The qualified name by which plugins provide and require the service whose table is `HaylenLocalizationPluralRulesTable`.
static const char HAYLEN_LOCALIZATION_PLURAL_RULES_SERVICE[] = "haylen.localization.PluralRules";

// The plural rules that plugins and scripts add for languages, which pick the plural forms of the texts of the catalog in place of the rules of the engine. Rules added for a language serve it and every language under it that has none of its own, so rules of `pt` serve `pt-BR`, and the rules added last answer first.
typedef struct HaylenLocalizationPluralRulesTable {
    // Adds the plural rules of a language under an owner, whose end removes them. The texts of the catalog take the rules from the next frame.
    HaylenResult (*add)(void* self, HaylenString language, HaylenObject rule, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes plural rules, so the rules under them pick the forms again.
    HaylenResult (*remove)(void* self, HaylenHandle rule, HaylenError* error);
} HaylenLocalizationPluralRulesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenLocalizationFormatterTable`.
static const char HAYLEN_LOCALIZATION_FORMATTER_SERVICE[] = "haylen.localization.Formatter";

// The formatter of numbers, dates and lists in a language, with the names and the facts of its calendar, which the runtime of each platform provides from the formatters of its system, so every language that the system knows is written as the system writes it. A plugin of the engine that provides the service replaces the formatter of the platform for that engine. A language that the formatter does not know takes the forms of its base language, or of the root language of the formatter.
typedef struct HaylenLocalizationFormatterTable {
    // Writes a number in a language. The text stays valid until the next call of the service.
    HaylenResult (*formatNumber)(void* self, HaylenString language, double value, const HaylenLocalizationFormatterNumberOptions* options, HaylenString* result, HaylenError* error);
    // Writes a moment in a language as a date, a time or both, in the Gregorian calendar. The text stays valid until the next call of the service.
    HaylenResult (*formatDate)(void* self, HaylenString language, int64_t seconds, const HaylenLocalizationFormatterDateOptions* options, HaylenString* result, HaylenError* error);
    // Joins texts into a list in a language. The text stays valid until the next call of the service.
    HaylenResult (*formatList)(void* self, HaylenString language, const HaylenString* items, size_t itemsCount, uint32_t type, HaylenString* result, HaylenError* error);
    // Returns the facts of the Gregorian calendar of a language, which date and time pickers lay out by.
    HaylenResult (*getCalendar)(void* self, HaylenString language, HaylenLocalizationFormatterCalendar* result, HaylenError* error);
    // Returns the name of a month as a language writes it alone, such as in the title of a calendar. The text stays valid until the next call of the service.
    HaylenResult (*getMonthName)(void* self, HaylenString language, int32_t month, uint32_t width, HaylenString* result, HaylenError* error);
    // Returns the name of a day of the week as a language writes it alone, such as in the header of a column of a calendar. The text stays valid until the next call of the service.
    HaylenResult (*getDayName)(void* self, HaylenString language, uint32_t day, uint32_t width, HaylenString* result, HaylenError* error);
    // Returns the name of a half of the day that a clock of twelve hours shows next to the hour. The text stays valid until the next call of the service.
    HaylenResult (*getDayPeriodName)(void* self, HaylenString language, uint32_t period, HaylenString* result, HaylenError* error);
} HaylenLocalizationFormatterTable;

#ifdef __cplusplus
}
#endif
