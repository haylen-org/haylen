// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `203266b8c2a2ac238af416fc9008cf9bbde8060163c0040c4568ab395a2088fe`.
#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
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

    virtual void write(const LogClient::Record& record) noexcept = 0;

  protected:
    LogProvider() = default;

  private:
    static void writeEntry(void* self, const HaylenCoreLogRecord* record) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Any, LogClient::kName, "write", {{record == nullptr ? nullptr : &record->header, HAYLEN_CORE_LOG_RECORD_TYPE, "haylen.core.Log.Record"}}}, [&]() noexcept { static_cast<LogProvider*>(self)->write(LogClient::Record::fromC(*record)); });
    }

    [[nodiscard]] static const HaylenCoreLogTable& getTable() noexcept {
        static constexpr HaylenCoreLogTable table{.write = &LogProvider::writeEntry};
        return table;
    }
};

} // namespace haylen::core
