#include "storage/ResumeStoreService.hpp"

#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::storage {

void ResumeStoreService::load() {
    for (const std::string& file : userStorage->list(kFolder)) {
        const std::filesystem::path path(file);
        if (path.parent_path() != kFolder || path.extension() != ".json") {
            continue;
        }

        try {
            find(path.stem().string()).load();
        } catch (const std::exception& error) {
            core::Log::warning("{}", core::ExceptionText::describe(error));
        }
    }
}

void ResumeStoreService::keep(std::string_view section, std::string_view value) {
    // clang-format off
    ContractRefusal::run([this, section, value] {
        validateName(section);
        ResumeState& state = find(section);
        state.set(value.empty() ? core::Json() : StoredJson::parse(value, std::format("The resume state \"{}\"", section)));
    });
    // clang-format on
}

ResumeStoreClient::Restored ResumeStoreService::getRestored(std::string_view section) {
    ContractRefusal::run([section] { validateName(section); });
    const auto found = sections.find(section);
    if (found == sections.end() || !found->second.getRestored()) {
        answer.clear();
        return {};
    }

    const ResumeState::Restored& restored = *found->second.getRestored();
    answer = restored.value.dump();
    return {.value = answer, .age = restored.age};
}

std::vector<ResumeStoreService::Write> ResumeStoreService::writeAll(bool kept, const UserStorage::Done<std::monostate>& done) {
    std::vector<Write> writes;
    writes.reserve(sections.size());
    for (auto& [name, state] : sections) {
        core::TaskHandle task = kept ? state.saveAsync(done) : state.discardAsync(done);
        writes.push_back({.name = std::format("the resume state \"{}\"", name), .task = std::move(task)});
    }

    return writes;
}

void ResumeStoreService::validateName(std::string_view section) {
    const auto allowed = [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '-' || letter == '.'; };
    if (section.empty() || std::isalpha(static_cast<unsigned char>(section.front())) == 0 || !std::ranges::all_of(section, allowed)) {
        throw std::invalid_argument(std::format("The resume state \"{}\" needs a name of letters, digits, dashes and dots that starts with a letter, such as \"app\".", section));
    }
}

ResumeState& ResumeStoreService::find(std::string_view section) {
    if (userStorage == nullptr) {
        throw std::logic_error("The storage plugin has not started.");
    }

    const auto found = sections.find(section);
    if (found != sections.end()) {
        return found->second;
    }

    std::string name(section);
    std::string file = std::format("{}/{}.json", kFolder, name);
    return sections.try_emplace(std::move(name), *userStorage, std::move(file)).first->second;
}

} // namespace haylen::storage
