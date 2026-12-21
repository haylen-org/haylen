#pragma once

#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "haylen/core/TaskHandle.hpp"
#include "haylen/storage/ResumeState.hpp"
#include "haylen/storage/ResumeStoreProvider.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::storage {

// The built-in provider of `haylen.storage.ResumeStore`, which keeps each section as a resume state in its own file of the folder `resume` of the user storage, such as `resume/navigation.json`.
class ResumeStoreService final : public ResumeStoreProvider {
  public:
    // A write that the store queued, named for the log of the storage.
    struct Write {
        std::string name;
        core::TaskHandle task;
    };

    // Takes the user storage once the engine starts the plugin.
    void start(UserStorage& storage) noexcept {
        userStorage = &storage;
    }

    // Reads every section that the run before left and removes its file, so a later launch never finds it again. A damaged section is logged and left out.
    void load();

    void keep(std::string_view section, std::string_view value) override;
    [[nodiscard]] ResumeStoreClient::Restored getRestored(std::string_view section) override;

    // Queues the write of every kept section, or the removal of every written one, with the other operations of the user storage, and returns them.
    [[nodiscard]] std::vector<Write> writeAll(bool kept, const UserStorage::Done<std::monostate>& done);

  private:
    static constexpr std::string_view kFolder = "resume";

    // Throws `std::invalid_argument` for a name that is not letters, digits, dashes and dots that start with a letter.
    static void validateName(std::string_view section);

    [[nodiscard]] ResumeState& find(std::string_view section);

    UserStorage* userStorage = nullptr;
    std::map<std::string, ResumeState, std::less<>> sections;

    // The text of the last answer of `getRestored`, which stays valid until the next call.
    std::string answer;
};

} // namespace haylen::storage
