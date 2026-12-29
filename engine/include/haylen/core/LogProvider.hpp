// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `a8491044d6ef226da9b21ae10f27bd4a33f12c68bc0dc328a2d0b89534b456d1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/LogClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Log`, whose object fills the table of the contract with the functions of the class.
class LogProvider {
  public:
    virtual ~LogProvider() = default;

    LogProvider(const LogProvider&) = delete;
    LogProvider& operator=(const LogProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LogClient getClient() noexcept {
        return LogClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LogProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LogProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] LogClient getInner() const noexcept {
        return LogClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void write(const LogClient::Record& record) = 0;
    virtual void addSink(HaylenCallback sink, const LogClient::SinkOptions& options) = 0;

  protected:
    LogProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult writeEntry(void* self, const HaylenCoreLogRecord* record, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Any, LogClient::kName, "write", {{record == nullptr ? nullptr : &record->header, HAYLEN_CORE_LOG_RECORD_TYPE, "haylen.core.Log.Record"}}}, [&] {
            core::ContractChain::requireKnown(record->header.next, static_cast<LogProvider*>(self)->getKnownChains(), LogClient::kName, "write");
            static_cast<LogProvider*>(self)->write(LogClient::Record::fromC(*record));
        });
        // clang-format on
    }

    static HaylenResult addSinkEntry(void* self, HaylenCallback sink, const HaylenCoreLogSinkOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, LogClient::kName, "addSink", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_LOG_SINK_OPTIONS_TYPE, "haylen.core.Log.SinkOptions"}}}, [&]() noexcept {
            core::ContractArguments::release(sink);
            if (options != nullptr && options->header.type == HAYLEN_CORE_LOG_SINK_OPTIONS_TYPE) {
                static_cast<LogProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            core::ContractChain::requireKnown(options->header.next, static_cast<LogProvider*>(self)->getKnownChains(), LogClient::kName, "addSink");
            core::ContractArguments::requireOwner(options->owner, LogClient::kName, "addSink", "options.owner");
            const auto optionsValue = LogClient::SinkOptions::fromC(*options);
            handed.pass();
            static_cast<LogProvider*>(self)->addSink(sink, optionsValue);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenCoreLogTable& getTable() noexcept {
        static constexpr HaylenCoreLogTable table{.write = &LogProvider::writeEntry, .addSink = &LogProvider::addSinkEntry};
        return table;
    }
};

} // namespace haylen::core
