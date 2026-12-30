#pragma once

#include <exception>
#include <utility>

#include "haylen/core/Failure.hpp"
#include "haylen/lua/CodedError.hpp"

namespace haylen::lua::storage {

// Runs a call of the storage and raises a failure that has a code, such as a device that is full, user data that the platform keeps from the app or a slot of a newer version of the app, as the table `{code, message, data}`, also one that reached the binding through a service of the plugin contract. A failure of the code `failed`, which nothing tells apart, raises its sentence.
class StorageFailures final {
  public:
    StorageFailures() = delete;

    template <typename Work> static decltype(auto) run(Work&& work) {
        try {
            return std::forward<Work>(work)();
        } catch (const std::exception& error) {
            const haylen::core::Failure failure = haylen::core::Failure::from(error);
            if (failure.code == haylen::core::Failure::kFailed) {
                throw;
            }

            throw lua::CodedError(failure.code, failure.message, failure.data);
        }
    }
};

} // namespace haylen::lua::storage
