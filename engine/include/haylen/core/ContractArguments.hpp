#pragma once

#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// Checks the objects and the owners that a call hands to a provider of the contract before the provider runs, so no provider ever calls an object without a table that the description does not mark as one that may be missing, and no registration stays without an owner that ends it. The generated providers check each object of a call, in its arguments and in the fields and the items of its structs, and the owner of each registration.
class ContractArguments final {
  public:
    // Holds the callbacks and the objects that a call hands over while it is on its way, and releases them unless the call got through, whatever refused it. The generated clients and the guards of the providers make one first, and the generated code calls `pass` right before the call reaches whoever takes them.
    template <typename Release> class Handover final {
      public:
        explicit Handover(Release value) noexcept : release(std::move(value)) {
            static_assert(std::is_nothrow_invocable_v<Release>, "Nothing that a refused call releases throws.");
        }
        ~Handover() {
            if (!passed) {
                release();
            }
        }

        Handover(const Handover&) = delete;
        Handover& operator=(const Handover&) = delete;

        void pass() noexcept {
            passed = true;
        }

      private:
        Release release;
        bool passed = false;
    };

    // Throws `ContractError` with `HAYLEN_RESULT_INVALID` for a call of `function` of `holder` whose argument, named by its path such as `options.screen`, holds no object.
    static void require(HaylenObject object, std::string_view holder, std::string_view function, std::string_view argument) {
        if (object.table == nullptr) {
            throw ContractError(HAYLEN_RESULT_INVALID, describe(holder, function, argument));
        }
    }

    // Throws `ContractError` with `HAYLEN_RESULT_INVALID` for a call that keeps an object, such as a registration, whose argument holds no object or one whose table leaves out a function that the interface requires.
    template <typename Client> static void requireWhole(HaylenObject object, std::string_view holder, std::string_view function, std::string_view argument) {
        require(object, holder, function, argument);
        requireWholeOrNone<Client>(object, holder, function, argument);
    }

    // Checks the table of an object that the description marks as one that may be missing like `requireWhole`.
    template <typename Client> static void requireWholeOrNone(HaylenObject object, std::string_view holder, std::string_view function, std::string_view argument) {
        const std::string_view missing = object.table == nullptr ? std::string_view() : Client(object).findMissing();
        if (!missing.empty()) {
            throw ContractError(HAYLEN_RESULT_INVALID, "The object for \"" + std::string(argument) + "\" of the call \"" + std::string(function) + "\" of \"" + std::string(holder) + "\" is not whole. Its table needs " + std::string(missing) + " of \"" + std::string(Client::kName) + "\".");
        }
    }

    // Throws `ContractError` with `HAYLEN_RESULT_INVALID` for a call of `function` of `holder` that registers something without an owner in its argument, which nothing would end.
    static void requireOwner(HaylenOwner owner, std::string_view holder, std::string_view function, std::string_view argument) {
        if (owner == 0) {
            throw ContractError(HAYLEN_RESULT_INVALID, "The call \"" + std::string(function) + "\" of \"" + std::string(holder) + "\" received no owner for \"" + std::string(argument) + "\", whose end ends what the call registers. Pass the lifetime of the plugin, or make an owner with \"Lifetimes.create\".");
        }
    }

    // Returns whether the argument of a function without errors holds an object. The call does nothing without one, and the checks of the contract write the sentence to their reporter.
    [[nodiscard]] static bool admit(HaylenObject object, std::string_view holder, std::string_view function, std::string_view argument) noexcept {
        if (object.table != nullptr) {
            return true;
        }

        ContractChecks::report([&] { return describe(holder, function, argument); });
        return false;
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
