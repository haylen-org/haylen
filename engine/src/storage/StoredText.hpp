#pragma once

#include <string>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::storage {

// Reads the text of a file whose reader tells damage by what the text holds, such as a save slot or the preferences. A file that the codec of the app answers with `invalid`, such as one that somebody changed, reads as no text at all, so it counts as damaged like any other, and the log shows the sentence of the codec. Every other failure says nothing about the file, such as a key that the system does not hand over yet, and throws.
class StoredText final {
  public:
    StoredText() = delete;

    [[nodiscard]] static std::string read(const UserStorage& storage, const std::string& path) {
        try {
            return storage.readText(path);
        } catch (const core::ContractError& refusal) {
            if (refusal.getResult() != HAYLEN_RESULT_INVALID) {
                throw;
            }

            core::Log::warning("The storage file \"{}\" could not be decoded. {}", path, refusal.what());
            return {};
        }
    }
};

} // namespace haylen::storage
