#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/text/Direction.hpp"

namespace haylen::localization {

// Translated text by key in the languages the app adds. The current language follows the languages the person prefers on the system, most preferred first, until the app chooses one, and either way it is the added language closest to what is wanted, then the fallback language. Keys missing from the current language come from the fallback language, and keys missing from both come back unchanged so the gap shows on screen. Every language tag may be written with `-` or `_` and in any case, and the catalog keeps it in the canonical form of BCP 47, such as `pt-BR`.
class Catalog final {
  public:
    Catalog() = default;
    ~Catalog();

    // The connections of the added texts name their catalog, so a catalog stays where it is.
    Catalog(const Catalog&) = delete;
    Catalog& operator=(const Catalog&) = delete;

    static constexpr std::string_view kService = "haylen.localization.Catalog";

    // The entry of a language table that declares the direction its language writes in, `leftToRight` or `rightToLeft`.
    static constexpr std::string_view kDirectionKey = "@direction";

    // The plural rules of a language that a plugin or the app adds: `select` picks the category of a count of things, as in "3 apples", and `selectOrdinal` the category of a rank, as in "3rd", which is `other` for every rank when it is empty.
    struct PluralRule {
        std::function<PluralRuleClient::Category(double count)> select;
        std::function<PluralRuleClient::Category(double count)> selectOrdinal;
    };

    // Adds the texts of a language table, which lie over the texts that the language already has, key by key, until the owner ends or the connection is disconnected, when the texts under them show again. Nested objects become dotted keys, and an object whose keys are only plural categories, `zero`, `one`, `two`, `few`, `many` and `other`, with always `other`, is a plural form. The `@direction` entry declares the direction of the language, which is left to right until a table declares otherwise. The first language added is the fallback language until the app names another, and a language leaves the catalog with the last of its tables. Throws `std::invalid_argument` for an empty name and for a wrong table, which adds nothing.
    core::Connection addTexts(const std::string& name, const core::JsonReader& table, core::Lifetime owner = {});

    // Replaces the texts of a language in a layer, such as the layer of a source of texts that a plugin added, which lies over the texts that `addTexts` added, key by key, while a layer of a higher number lies over one of a lower number. The table is read as `addTexts` reads it, and it adds no language, so its texts show only while its language is the current or the fallback language.
    void setLayer(std::uint64_t layer, const std::string& name, const core::JsonReader& table);

    // Removes every text of a layer, so the texts under it show again.
    void removeLayer(std::uint64_t layer);

    // Chooses the language of the app, which stays chosen while languages are added, so the current language is the added one closest to it, or the fallback language when none is close.
    void setLanguage(std::string_view value);

    // Lets the current language follow the languages of the system again, the first of them with a close added language winning.
    void followSystem();
    [[nodiscard]] bool isFollowingSystem() const noexcept {
        return choice.empty();
    }

    // Takes the languages the person prefers on the system, most preferred first, which the engine hands over whenever the system reports a change.
    void setSystemLanguages(std::span<const std::string> value);
    [[nodiscard]] const std::vector<std::string>& getSystemLanguages() const noexcept {
        return systemLanguages;
    }

    void setFallback(std::string_view value);
    [[nodiscard]] const std::string& getLanguage() const noexcept {
        return language;
    }
    [[nodiscard]] const std::string& getFallback() const noexcept {
        return fallback;
    }

    // Returns the added languages in the order they were first added.
    [[nodiscard]] const std::vector<std::string>& getLanguages() const noexcept {
        return languages;
    }

    // Returns the direction a loaded language writes in, left to right or right to left.
    [[nodiscard]] text::Direction getDirection(std::string_view name) const;

    [[nodiscard]] bool has(std::string_view key) const;

    // Returns a number that grows whenever a text that `getText` returns may change, which starts above 0.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision + *ruleChanges;
    }

    // Adds the plural rules of a language, which pick the plural forms of its texts and of the languages under it without rules of their own, such as `pt-BR` under `pt`, in place of the rules of the engine, until the owner ends or the connection is disconnected. The rules added last answer first. Throws `std::invalid_argument` for a text that is no language tag and for rules without `select`.
    core::Connection addPluralRules(std::string_view name, PluralRule rule, core::Lifetime owner);

    // Returns the plural category of a count of things in a language by the rules added for the language or the closest language above it, and by the rules of the engine otherwise.
    [[nodiscard]] PluralRuleClient::Category selectPlural(std::string_view name, double count) const;

    // Returns the plural category of a rank in a language, as `selectPlural` does for a count.
    [[nodiscard]] PluralRuleClient::Category selectOrdinal(std::string_view name, double count) const;

    // Replaces `{name}` placeholders with the arguments, a map of their names or nothing, and `{{` and `}}` with single braces. A `count` argument picks the plural form by the plural rules of the language that holds the text, an `ordinal` argument of `true` picks it by the ordinal rules, a `zero` form takes a count of 0 whatever the rules say, and a form that the entry lacks falls back to `other`. Throws `std::invalid_argument` for arguments that are no map.
    [[nodiscard]] std::string getText(std::string_view key, const core::Variant& arguments = {}) const;

    // Appends what `getText` returns to a text that keeps its storage, such as a label that the UI translates every frame.
    void appendText(std::string& text, std::string_view key, const core::Variant& arguments) const;

    // Fills a text that is not in the catalog the way the catalog fills its own: `{name}` placeholders take the arguments, `{{` and `}}` give single braces, and a placeholder without an argument stays as it is.
    [[nodiscard]] static std::string format(std::string_view pattern, const core::Variant& arguments);

    // Turns every text of the catalog into a pseudo translation while it is on: accented letters, a third longer and between guillemets, with the placeholders and the tags of rich text kept. Text that overflows its space, that a font cannot draw or that skipped the catalog then shows without translating the app.
    void setPseudo(bool value) noexcept {
        pseudo = value;
        ++revision;
    }
    [[nodiscard]] bool isPseudo() const noexcept {
        return pseudo;
    }

    // Returns the added language closest to a language tag: the tag itself, then the tag without its last subtag, again and again, such as `zh-Hans` and `zh` for `zh-Hans-CN`, then the first added language of the same language whose script agrees, such as `pt-BR` for `pt-PT`.
    [[nodiscard]] std::optional<std::string> findBestMatch(std::string_view tag) const;

    // Returns the canonical form of a language tag, such as `pt-BR` for `pt_br`, and throws `std::invalid_argument` for a text that is no language tag.
    [[nodiscard]] static std::string normalizeTag(std::string_view tag);

  private:
    using Table = std::map<std::string, core::Json, std::less<>>;

    // The texts of one language table that was added, which leave the catalog with their connection.
    struct Addition final : core::Connection::Link {
        Catalog* catalog = nullptr;
        std::string language;
        std::optional<text::Direction> direction;
        core::Connection ending;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return catalog != nullptr;
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    // A text with the table that brought it, whose place under a key follows the order of the tables.
    struct Text {
        const Addition* source = nullptr;
        core::Json value;
    };
    using Texts = std::map<std::string, std::vector<Text>, std::less<>>;

    // Plural rules that were added, which count every change of their own in `changes`, so the revision grows when they leave with their owner.
    struct AddedRule final : core::Connection::Link {
        std::string language;
        PluralRule rule;
        std::shared_ptr<std::uint64_t> changes;
        core::Connection ending;
        bool connected = true;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected;
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };
    using Tables = std::map<std::string, Table, std::less<>>;

    // The texts of a layer by language.
    struct Layer {
        std::uint64_t number = 0;
        Tables tables;
        std::map<std::string, text::Direction, std::less<>> directions;
    };

    static constexpr std::size_t kMaxDepth = 32;

    // The room of the shortest text of any number of 64 bits.
    static constexpr std::size_t kNumberSize = 32;

    // The largest number that shows as a whole number without a fraction.
    static constexpr double kWholeNumberLimit = 1e15;

    // A plural form holds only texts of plural categories, and always `other`.
    [[nodiscard]] static bool isPlural(const core::Json& value);
    static void flatten(const core::JsonReader& value, std::size_t depth, Table& entries);

    // Adds the entries of a language table to the table of its language, and returns the direction that the table declares.
    [[nodiscard]] static std::optional<text::Direction> read(const core::JsonReader& table, Table& entries);
    static void checkArguments(const core::Variant& arguments);
    [[nodiscard]] static const core::Variant* findArgument(const core::Variant& arguments, std::string_view name);
    [[nodiscard]] static std::optional<double> findCount(const core::Variant& arguments);
    static void appendFormatted(std::string& text, std::string_view pattern, const core::Variant& arguments);
    static void appendArgument(std::string& text, const core::Variant& value);
    static void appendInteger(std::string& text, std::int64_t number);
    static void appendNumber(std::string& text, double number);
    [[nodiscard]] static std::string translatePseudo(std::string_view pattern);

    [[nodiscard]] static const core::Json* findEntry(const Tables& source, std::string_view tag, std::string_view key);

    // Returns the rules added last for the language or the closest language above it that are connected and not blocked.
    [[nodiscard]] std::shared_ptr<const AddedRule> findPluralRule(std::string_view name) const;

    // Returns the text that shows under a key of the added tables of a language, the one added last.
    [[nodiscard]] const core::Json* findText(std::string_view tag, std::string_view key) const;

    // Takes the texts of a table out, with its language once no other table of it is left.
    void remove(const Addition& addition);

    // Returns the entry and the language that holds it.
    [[nodiscard]] std::pair<const core::Json*, const std::string*> find(std::string_view key) const;
    void requireLanguage(std::string_view name) const;

    // Makes the current language the added language closest to the choice of the app, or to the first language of the system that has one, and the fallback language otherwise.
    void resolveLanguage();

    std::map<std::string, Texts, std::less<>> texts;

    // The added tables in the order they were added.
    std::vector<std::shared_ptr<Addition>> additions;

    // The layers in ascending order of their numbers.
    std::vector<Layer> layers;
    std::vector<std::string> languages;
    std::vector<std::string> systemLanguages;
    std::string choice;
    std::string language;
    std::string fallback;
    bool pseudo = false;
    std::uint64_t revision = 1;
    std::vector<std::shared_ptr<AddedRule>> pluralRules;
    std::shared_ptr<std::uint64_t> ruleChanges = std::make_shared<std::uint64_t>(0);
};

} // namespace haylen::localization
