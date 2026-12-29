// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `6dc222f45aa7c7123354950cbbc07350d6406adfe910d247fbfe89e677caabea`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/RecognizerClient.hpp"
#include "haylen/input/RecognizersClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Recognizers`, whose object fills the table of the contract with the functions of the class.
class RecognizersProvider {
  public:
    virtual ~RecognizersProvider() = default;

    RecognizersProvider(const RecognizersProvider&) = delete;
    RecognizersProvider& operator=(const RecognizersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RecognizersClient getClient() noexcept {
        return RecognizersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RecognizersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RecognizersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] RecognizersClient getInner() const noexcept {
        return RecognizersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(RecognizerClient recognizer, std::span<const HaylenString> types, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle recognizer) = 0;
    virtual void emit(HaylenHandle recognizer, const RecognizersClient::Gesture& gesture) = 0;
    virtual void listen(HaylenCallback heard, HaylenOwner owner) = 0;

  protected:
    RecognizersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject recognizer, const HaylenString* types, size_t typesCount, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecognizersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<RecognizerClient>(recognizer, RecognizersClient::kName, "add", "recognizer");
            haylen::core::ContractArguments::requireOwner(owner, RecognizersClient::kName, "add", "owner");
            *result = static_cast<RecognizersProvider*>(self)->add(RecognizerClient(recognizer), typesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(types, typesCount), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle recognizer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecognizersClient::kName, "remove", {}}, [&] { static_cast<RecognizersProvider*>(self)->remove(recognizer); });
    }

    static HaylenResult emitEntry(void* self, HaylenHandle recognizer, const HaylenInputRecognizersGesture* gesture, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecognizersClient::kName, "emit", {{gesture == nullptr ? nullptr : &gesture->header, HAYLEN_INPUT_RECOGNIZERS_GESTURE_TYPE, "haylen.input.Recognizers.Gesture"}}}, [&] {
            haylen::core::ContractChain::requireKnown(gesture->header.next, static_cast<RecognizersProvider*>(self)->getKnownChains(), RecognizersClient::kName, "emit");
            static_cast<RecognizersProvider*>(self)->emit(recognizer, RecognizersClient::Gesture::fromC(*gesture));
        });
        // clang-format on
    }

    static HaylenResult listenEntry(void* self, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecognizersClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            haylen::core::ContractArguments::requireOwner(owner, RecognizersClient::kName, "listen", "owner");
            handed.pass();
            static_cast<RecognizersProvider*>(self)->listen(heard, owner);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenInputRecognizersTable& getTable() noexcept {
        static constexpr HaylenInputRecognizersTable table{.add = &RecognizersProvider::addEntry, .remove = &RecognizersProvider::removeEntry, .emit = &RecognizersProvider::emitEntry, .listen = &RecognizersProvider::listenEntry};
        return table;
    }
};

} // namespace haylen::input
