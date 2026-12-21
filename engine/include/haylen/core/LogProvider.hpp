// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `81c58bfeebb6e2e0a690f87a14fb097c9d6b2923ccd0364a0066a9a5082c64c3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void write(const LogClient::Record& record) = 0;
    virtual void addSink(HaylenCallback sink, const LogClient::SinkOptions& options) = 0;

  protected:
    LogProvider() = default;

  private:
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
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, LogClient::kName, "addSink", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_LOG_SINK_OPTIONS_TYPE, "haylen.core.Log.SinkOptions"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<LogProvider*>(self)->getKnownChains(), LogClient::kName, "addSink");
            static_cast<LogProvider*>(self)->addSink(sink, LogClient::SinkOptions::fromC(*options));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenCoreLogTable& getTable() noexcept {
        static constexpr HaylenCoreLogTable table{.write = &LogProvider::writeEntry, .addSink = &LogProvider::addSinkEntry};
        return table;
    }
};

} // namespace haylen::core
