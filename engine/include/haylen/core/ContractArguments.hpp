#pragma once

#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// Checks the objects that a call hands to a provider of the contract before the provider runs, so no provider ever calls an object without a table that the description does not mark as one that may be missing. The generated providers check each object of a call, in its arguments and in the fields and the items of its structs.
class ContractArguments final {
  public:
    // Throws `ContractError` with `HAYLEN_RESULT_INVALID` for a call of `function` of `holder` whose argument, named by its path such as `options.screen`, holds no object.
    static void require(HaylenObject object, std::string_view holder, std::string_view function, std::string_view argument) {
        if (object.table == nullptr) {
            throw ContractError(HAYLEN_RESULT_INVALID, describe(holder, function, argument));
        }
    }

    // Returns whether the argument of a function without errors holds an object. The call does nothing without one, and the development checks write the sentence to their reporter.
    [[nodiscard]] static bool admit(HaylenObject object, std::string_view holder, std::string_view function, std::string_view argument) noexcept {
        if (object.table != nullptr) {
            return true;
        }

        ContractChecks::report([&] { return describe(holder, function, argument); });
        return false;
    }

    // Runs the checks of a call that hands over callbacks and objects, and releases them when a check refuses the call, since the provider that takes them over never runs.
    template <typename Checks, typename Release> static void check(Checks&& checks, Release&& release) {
        try {
            std::forward<Checks>(checks)();
        } catch (...) {
            std::forward<Release>(release)();
            throw;
        }
    }

    static void release(HaylenCallback callback) noexcept {
        if (callback.release != nullptr) {
            callback.release(callback.user);
        }
    }

    // Releases an object that the call handed over, through the client of its interface.
    template <typename Client> static void release(HaylenObject object) noexcept {
        if (object.table != nullptr) {
            Client(object).release();
        }
    }

  private:
    [[nodiscard]] static std::string describe(std::string_view holder, std::string_view function, std::string_view argument) {
        return "The call \"" + std::string(function) + "\" of \"" + std::string(holder) + "\" received no object for \"" + std::string(argument) + "\". Pass the object that implements it.";
    }
};

} // namespace haylen::core
