// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `353f61016c6596ec926a284a01c96370a736864e2029ed1906ce6295b8ef5c94`.
#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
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
        core::ContractGuard::call([&]() noexcept { static_cast<LogProvider*>(self)->write(LogClient::Record::fromC(*record)); });
    }

    [[nodiscard]] static const HaylenCoreLogTable& getTable() noexcept {
        static constexpr HaylenCoreLogTable table{.write = &LogProvider::writeEntry};
        return table;
    }
};

} // namespace haylen::core
