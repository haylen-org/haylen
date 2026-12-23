#include "common/CommandLine.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace haylen::tools::common {

CommandLine::CommandLine(std::span<const std::string> words) {
    for (std::size_t index = 0; index < words.size(); ++index) {
        const std::string& word = words[index];
        if (!word.starts_with("--")) {
            positionals.push_back(word);
            continue;
        }

        const std::string name = word.substr(2);
        if (index + 1 < words.size() && !words[index + 1].starts_with("--")) {
            if (!options.try_emplace(name, words[++index]).second) {
                throw std::invalid_argument("The option \"--" + name + "\" is given twice.");
            }

            continue;
        }

        flags.push_back(name);
    }
}

std::string CommandLine::takePositional(std::string_view name) {
    if (positionals.empty()) {
        throw std::invalid_argument("The command needs the " + std::string(name) + ".");
    }

    std::string value = std::move(positionals.front());
    positionals.erase(positionals.begin());
    return value;
}

std::optional<std::string> CommandLine::takeOptional(std::string_view name) {
    const auto found = options.find(name);
    if (found == options.end()) {
        return std::nullopt;
    }

    std::string value = std::move(found->second);
    options.erase(found);
    return value;
}

std::string CommandLine::takeOption(std::string_view name) {
    std::optional<std::string> value = takeOptional(name);
    if (!value) {
        throw std::invalid_argument("The command needs the option \"--" + std::string(name) + "\".");
    }

    return std::move(*value);
}

std::optional<std::uint64_t> CommandLine::takeOptionalNumber(std::string_view name) {
    const std::optional<std::string> text = takeOptional(name);
    if (!text) {
        return std::nullopt;
    }

    std::uint64_t value = 0;
    const auto [end, error] = std::from_chars(text->data(), text->data() + text->size(), value);
    if (error != std::errc() || end != text->data() + text->size()) {
        throw std::invalid_argument("The option \"--" + std::string(name) + "\" takes a whole number, not \"" + *text + "\".");
    }

    return value;
}

std::optional<double> CommandLine::takeOptionalDecimal(std::string_view name) {
    const std::optional<std::string> text = takeOptional(name);
    if (!text) {
        return std::nullopt;
    }

    return parseDecimal(name, *text);
}

std::vector<double> CommandLine::takeDecimals(std::string_view name) {
    std::vector<double> values;
    for (const std::string& part : takeList(name)) {
        values.push_back(parseDecimal(name, part));
    }

    return values;
}

std::vector<std::string> CommandLine::takeList(std::string_view name) {
    const std::optional<std::string> text = takeOptional(name);
    std::vector<std::string> parts;
    if (!text) {
        return parts;
    }

    std::size_t start = 0;
    while (start <= text->size()) {
        const std::size_t end = std::min(text->find(',', start), text->size());
        parts.push_back(text->substr(start, end - start));
        start = end + 1;
    }

    return parts;
}

// The stream reads the number in the classic locale, so a decimal point is a point on every machine.
double CommandLine::parseDecimal(std::string_view name, const std::string& text) {
    std::istringstream stream(text);
    stream.imbue(std::locale::classic());
    double value = 0.0;
    stream >> value;
    if (stream.fail() || !stream.eof() || !std::isfinite(value)) {
        throw std::invalid_argument("The option \"--" + std::string(name) + "\" takes a number, such as \"0.5\", not \"" + text + "\".");
    }

    return value;
}

std::uint64_t CommandLine::takeNumber(std::string_view name) {
    const std::optional<std::uint64_t> value = takeOptionalNumber(name);
    if (!value) {
        throw std::invalid_argument("The command needs the option \"--" + std::string(name) + "\".");
    }

    return *value;
}

bool CommandLine::takeFlag(std::string_view name) {
    const auto found = std::ranges::find(flags, name);
    if (found == flags.end()) {
        return false;
    }

    flags.erase(found);
    return true;
}

void CommandLine::finish() const {
    if (!positionals.empty()) {
        throw std::invalid_argument("The command takes no argument \"" + positionals.front() + "\".");
    }

    if (!options.empty()) {
        throw std::invalid_argument("The command takes no option \"--" + options.begin()->first + "\".");
    }

    if (!flags.empty()) {
        throw std::invalid_argument("The command takes no option \"--" + flags.front() + "\", or it needs a value.");
    }
}

int CommandLine::run(std::ostream& errors, const std::function<void()>& command) {
    try {
        command();
        return 0;
    } catch (const std::filesystem::filesystem_error& error) {
        errors << "Error: " << describeFileSystem(error) << '\n';
        return 1;
    } catch (const std::exception& error) {
        errors << "Error: " << error.what() << '\n';
        return 1;
    }
}

std::string CommandLine::toOptionName(std::string_view property) {
    std::string name;
    for (const char letter : property) {
        if (letter >= 'A' && letter <= 'Z') {
            name += '-';
            name += static_cast<char>(letter - 'A' + 'a');
            continue;
        }

        name += letter;
    }

    return name;
}

std::string CommandLine::describeFileSystem(const std::filesystem::filesystem_error& error) {
    const std::string reason = error.code().message();
    if (error.path1().empty()) {
        return "The file system refused the command: " + reason + ".";
    }

    return "The file system refused to work with \"" + error.path1().generic_string() + "\": " + reason + ".";
}

void CommandLine::checkRange(std::string_view name, const core::TypeDescriptor::Property& property, double value) {
    const std::optional<core::TypeDescriptor::Range>& range = property.getRange();
    if (range && (value < range->min || value > range->max)) {
        throw std::invalid_argument(std::format("The option \"--{}\" takes {} to {}, not {}.", name, range->min, range->max, value));
    }
}

void CommandLine::refuseName(std::string_view name, std::span<const std::string_view> known, std::string_view value) {
    std::string names;
    for (const std::string_view entry : known) {
        names += names.empty() ? "" : ", ";
        names += std::format("\"{}\"", entry);
    }

    throw std::invalid_argument(std::format("The option \"--{}\" takes one of {}, not \"{}\".", name, names, value));
}

void CommandLine::writeName(const core::TypeDescriptor& type, void* object, const core::TypeDescriptor::Property& property, std::string_view name, const std::string& value) {
    if (!property.findEnumValue(value)) {
        refuseName(name, property.getEnumNames(), value);
    }

    type.write(object, property, core::Variant::of(value));
}

} // namespace haylen::tools::common
