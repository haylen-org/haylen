#pragma once

#include <exception>
#include <optional>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/storage/WriteError.hpp"

namespace haylen::lua::storage {

// Runs a write of the storage and raises a failure that a script acts on, such as a device that is full, as the table `{code, message}`, also one that reached the binding through a service of the plugin contract. Every other failure raises its sentence.
class WriteFailures final {
  public:
    WriteFailures() = delete;

    template <typename Work> static decltype(auto) run(Work&& work) {
        using Reason = haylen::storage::WriteError::Reason;
        try {
            return std::forward<Work>(work)();
        } catch (const std::exception& error) {
            const haylen::core::Failure failure = haylen::core::Failure::from(error);
            const std::optional<Reason> reason = haylen::core::EnumNames<Reason>::fromName(failure.code);
            if (!reason || *reason == Reason::Failed) {
                throw;
            }

            throw lua::CodedError(failure.code, failure.message);
        }
    }
};

} // namespace haylen::lua::storage
