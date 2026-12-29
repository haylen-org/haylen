#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::tools::common {

// The words of the command line of a host tool: the positional arguments in order and the options by name, each of which a command takes once.
class CommandLine final {
  public:
    explicit CommandLine(std::span<const std::string> words);

    [[nodiscard]] std::string takePositional(std::string_view name);
    [[nodiscard]] std::string takeOption(std::string_view name);
    [[nodiscard]] std::optional<std::string> takeOptional(std::string_view name);
    [[nodiscard]] std::optional<std::uint64_t> takeOptionalNumber(std::string_view name);
    [[nodiscard]] std::optional<double> takeOptionalDecimal(std::string_view name);
    // Reads an option of numbers separated by commas, such as `--levels 0.5,0.25`, or none without the option.
    [[nodiscard]] std::vector<double> takeDecimals(std::string_view name);
    // Reads an option of texts separated by commas, or none without the option.
    [[nodiscard]] std::vector<std::string> takeList(std::string_view name);
    // Reads an option of names of an enum separated by commas, such as `--formats astc,none`, or none without the option.
    template <typename Enum> [[nodiscard]] std::vector<Enum> takeNames(std::string_view name);
    [[nodiscard]] std::uint64_t takeNumber(std::string_view name);
    [[nodiscard]] bool takeFlag(std::string_view name);

    // Reads options through the type that describes them, each from the option named after its property in dashes, such as `--max-hulls` for `maxHulls`, within the range of the property, and keeps the default of every other. A property of a whole number takes a whole number, a property of a decimal number a decimal one, an enum takes the name of a value and a property of a truth value is a flag.
    template <typename Options> [[nodiscard]] Options takeOptions();

    // Reads a number of an option, with a sentence that names the option for a text that is none.
    [[nodiscard]] static double parseDecimal(std::string_view name, const std::string& text);

    // Throws for the words that no part of the command took.
    void finish() const;

    // Runs a command of a tool, prints its failure as one sentence after `Error: ` and returns the exit code of the process.
    [[nodiscard]] static int run(std::ostream& errors, const std::function<void()>& command);

  private:
    [[nodiscard]] static std::string toOptionName(std::string_view property);
    [[noreturn]] static void refuseName(std::string_view name, std::span<const std::string_view> known, std::string_view value);
    // A failure of the file system in plain words, with the path it concerns and the reason of the system, without the name of the operation of the standard library.
    [[nodiscard]] static std::string describeFileSystem(const std::filesystem::filesystem_error& error);
    static void checkRange(std::string_view name, const core::TypeDescriptor::Property& property, double value);
    static void writeName(const core::TypeDescriptor& type, void* object, const core::TypeDescriptor::Property& property, std::string_view name, const std::string& value);

    std::vector<std::string> positionals;
    std::map<std::string, std::string, std::less<>> options;
    std::vector<std::string> flags;
};

template <typename Enum> std::vector<Enum> CommandLine::takeNames(std::string_view name) {
    std::vector<Enum> values;
    for (const std::string& part : takeList(name)) {
        const std::optional<Enum> value = core::EnumNames<Enum>::fromName(part);
        if (!value) {
            std::vector<std::string_view> known;
            for (const auto& entry : core::EnumNames<Enum>::kNames) {
                known.push_back(entry.first);
            }

            refuseName(name, known, part);
        }

        values.push_back(*value);
    }

    return values;
}

template <typename Options> Options CommandLine::takeOptions() {
    core::TypeRegistry types;
    const core::TypeDescriptor& type = types.add<Options>();
    Options result;
    for (const core::TypeDescriptor::Property& property : type.getProperties()) {
        const std::string name = toOptionName(property.getName());
        if (property.isEnum()) {
            const std::optional<std::string> given = takeOptional(name);
            if (given) {
                writeName(type, &result, property, name, *given);
            }

            continue;
        }

        const core::Variant::Kind kind = type.read(&result, property).getKind();
        if (kind == core::Variant::Kind::Boolean) {
            if (takeFlag(name)) {
                type.write(&result, property, core::Variant::fromBool(true));
            }

            continue;
        }

        if (kind == core::Variant::Kind::Number) {
            const std::optional<double> given = takeOptionalDecimal(name);
            if (given) {
                checkRange(name, property, *given);
                type.write(&result, property, core::Variant::fromNumber(*given));
            }

            continue;
        }

        const std::optional<std::uint64_t> given = takeOptionalNumber(name);
        if (given) {
            checkRange(name, property, static_cast<double>(*given));
            type.write(&result, property, core::Variant::of(*given));
        }
    }

    return result;
}

} // namespace haylen::tools::common
