#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/debug/Picking.hpp"

namespace haylen::debug {

// Lists and edits the values of the running app for the inspector of the debug tools, by a path of keys from one of its roots, through the provider that the runtime of the scripts of the app gives the debug plugin.
class Inspector final {
  public:
    static constexpr std::size_t kMaxEntries = 200;
    static constexpr std::size_t kMaxValueText = 120;

    // What the type registry tells of a property, its group, its hint, its range, its unit and the names of the values of an enum, which an entry of another value leaves empty.
    struct Metadata {
        std::string group;
        std::string hint;
        std::optional<core::TypeDescriptor::Range> range;
        std::string unit;
        std::vector<std::string> options;

        void clear() noexcept;
    };

    struct Entry {
        std::string key;
        std::string type;
        std::string value;
        bool editable = false;
        bool expandable = false;
        Metadata metadata{};
    };

    // The entries of a listing and the storage that lists them, which a reader keeps so that listing the same values again allocates nothing.
    struct Listing {
        std::vector<Entry> entries;

        // The entries in the order the value holds them, and the places that sort them.
        std::vector<Entry> found;
        std::vector<std::size_t> order;
    };

    // Fills a listing entry by entry in the storage that its entries hold, so listing the same values again allocates nothing, and drops the entries past the last one that it wrote as it goes.
    class Writer final {
      public:
        explicit Writer(Listing& target) noexcept : listing(target) {}
        ~Writer();
        Writer(const Writer&) = delete;
        Writer& operator=(const Writer&) = delete;

        // Whether the listing holds `kMaxEntries` entries, past which `add` takes no more.
        [[nodiscard]] bool isFull() const noexcept {
            return count >= kMaxEntries;
        }

        // Adds an entry of a value that nobody edits, whose value and metadata are empty. Throws `std::length_error` for a full listing.
        Entry& add(std::string_view key, std::string_view type, bool expandable);

      private:
        Listing& listing;
        std::size_t count = 0;
    };

    // What lists and edits the values of the app, such as the values of its Lua state.
    class Provider {
      public:
        virtual ~Provider() = default;

        // Lists into `listing` the roots for an empty path, and otherwise the keys or properties of the value at the path, sorted by key, at most `kMaxEntries`. Throws `std::invalid_argument` for a path that leads nowhere.
        virtual void list(std::span<const std::string> path, Listing& listing) = 0;

        // Sets the value at the path from text, read as the kind of value it holds now: a number, `true` or `false`, a string, the name of a value of an enum, the numbers of a vector or a rotation apart by commas, or a color such as `#FF8800` or its numbers.
        virtual void set(std::span<const std::string> path, std::string_view text) = 0;

        // Makes the thing that the tag of a pick names the root `selected`, and returns `false` when no value of the app answers to the tag, such as a thing that is gone.
        virtual bool select(const Picking::Tag& tag) = 0;
        virtual void clearSelection() = 0;
    };

    // A root that a plugin adds next to the roots of the scripts, such as the values of the runtime of a language, which lists and edits the values under it by the keys of a path after its name.
    class Root {
      public:
        virtual ~Root() = default;

        // Writes the short text that the list of the roots shows next to the name, such as `3 objects`, into the storage of `value`.
        virtual void summarize(std::string& value) = 0;

        // Lists into `listing` the values under the path inside the root, which is empty for the values of the root itself, at most `kMaxEntries`. Throws `std::invalid_argument` for a path that leads nowhere.
        virtual void list(std::span<const std::string> path, Listing& listing) = 0;

        // Sets the value at the path inside the root from text. Throws `std::invalid_argument` for a path that leads nowhere or a text that the value cannot take.
        virtual void set(std::span<const std::string> path, std::string_view text) = 0;

        // Shows on the screen the value at the path inside the root, which the person selected in the inspector, until another path follows. An empty path, or one of a value that is gone or that shows nowhere, shows nothing.
        virtual void highlight(std::span<const std::string>) {}
    };

    Inspector() = delete;

    // Splits a path such as `watched.player.speed` into its keys.
    [[nodiscard]] static std::vector<std::string> splitPath(std::string_view path);

    // Describes an entry as the object `{key, type, value, editable, expandable}` that tools read, with the `group`, `hint`, `min`, `max` and `step` of its range, `unit` and `options` of a property that has them.
    [[nodiscard]] static core::Json describeEntry(const Entry& entry);

    // Joins keys into a path such as `watched.player.speed`, or adds one key to the end of a path in the storage it holds.
    [[nodiscard]] static std::string joinPath(std::span<const std::string> path);
    static void appendKey(std::string& path, std::string_view key);

    // Appends the text as whole characters up to the limit of bytes, with every byte that is not UTF-8 replaced, so a description reaches the window and an editor as valid text.
    static void appendText(std::string& output, std::string_view text, std::size_t limit);

    // Appends the shortest text that reads back as the number, which allocates nothing while the text has room. A number that a `float` holds takes the shortest text of that `float`, such as `0.3`.
    static void appendNumber(std::string& output, double value);
    static void appendInteger(std::string& output, std::int64_t value);

    // Appends numbers as `(1, 2.5, 3)`, and a count with its noun, such as `1 object` or `3 objects`.
    static void appendTuple(std::string& output, std::span<const float> values);
    static void appendTuple(std::string& output, std::span<const double> values);
    static void appendCount(std::string& output, std::size_t count, std::string_view one, std::string_view many);

    // Reads as many finite numbers as `values` holds, apart by commas and inside parentheses or not, and returns `false` for any other text.
    [[nodiscard]] static bool readNumbers(std::string_view text, std::span<float> values) noexcept;
    [[nodiscard]] static bool readNumbers(std::string_view text, std::span<double> values) noexcept;

    // Reads a key of digits alone, such as the place of an item that counts from 1, or returns nothing for any other key.
    [[nodiscard]] static std::optional<std::uint32_t> readIndex(std::string_view key) noexcept;

  private:
    template <typename Number> static void appendEach(std::string& output, std::span<const Number> values);
    template <typename Number> [[nodiscard]] static bool readEach(std::string_view text, std::span<Number> values) noexcept;
};

} // namespace haylen::debug
