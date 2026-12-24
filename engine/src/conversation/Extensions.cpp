#include "haylen/conversation/Extensions.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <utility>

namespace haylen::conversation {

core::Connection Extensions::addFunction(std::string_view name, Function function, core::Lifetime owner) {
    if (!isName(name, '_')) {
        throw std::invalid_argument(std::format("A function of conversations needs a name of letters, digits, \"_\" and \".\" that starts with a letter, such as \"quests.done\", not \"{}\".", name));
    }

    if (!function) {
        throw std::invalid_argument(std::format("The function \"{}\" of conversations needs the code that answers its calls.", name));
    }

    return add(functions, name, std::move(function), std::move(owner), "function");
}

// The id of a plugin may join its words with dashes, which the names of functions leave out, since a dash subtracts in an expression.
core::Connection Extensions::addStepType(std::string_view key, StepType type, core::Lifetime owner) {
    const std::size_t dot = key.find('.');
    if (!isName(key, '-') || dot == std::string_view::npos) {
        throw std::invalid_argument(std::format("A kind of step of conversations needs a key of the id of its plugin, a dot and a word, such as \"camera.shot\", not \"{}\".", key));
    }

    if (!type) {
        throw std::invalid_argument(std::format("The kind of step \"{}\" of conversations needs the code that runs its steps.", key));
    }

    return add(stepTypes, key, std::move(type), std::move(owner), "kind of step");
}

std::shared_ptr<const Extensions::Function> Extensions::findFunction(std::string_view name) const {
    return find(functions, name);
}

std::shared_ptr<const Extensions::StepType> Extensions::findStepType(std::string_view key) const {
    return find(stepTypes, key);
}

template <typename T> core::Connection Extensions::add(std::vector<std::shared_ptr<Entry<T>>>& entries, std::string_view name, T value, core::Lifetime owner, std::string_view kind) {
    std::erase_if(entries, [](const std::shared_ptr<Entry<T>>& entry) { return !entry->isConnected(); });
    if (std::ranges::any_of(entries, [name](const std::shared_ptr<Entry<T>>& entry) { return entry->name == name && !entry->owner.isRetiring(); })) {
        throw std::invalid_argument(std::format("Another {} of conversations takes the name \"{}\".", kind, name));
    }

    auto entry = std::make_shared<Entry<T>>();
    entry->name = std::string(name);
    entry->extension = std::move(value);
    entry->owner = std::move(owner);
    entries.push_back(entry);
    return core::Connection(entry);
}

template <typename T> std::shared_ptr<const T> Extensions::find(const std::vector<std::shared_ptr<Entry<T>>>& entries, std::string_view name) {
    for (const std::shared_ptr<Entry<T>>& entry : std::views::reverse(entries)) {
        if (entry->name == name && entry->isConnected() && !entry->isBlocked()) {
            return std::shared_ptr<const T>(entry, &entry->extension);
        }
    }

    return nullptr;
}

bool Extensions::isName(std::string_view name, char sign) noexcept {
    if (name.empty() || std::isalpha(static_cast<unsigned char>(name.front())) == 0 || name.back() == '.') {
        return false;
    }

    return std::ranges::all_of(name, [sign](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '_' || letter == '.' || letter == sign; });
}

} // namespace haylen::conversation
