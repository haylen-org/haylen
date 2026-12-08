// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `4a1a08d22c2efcd7284ca23dfcd8f63760f2e222e19ea73b21261cabc192f6f0`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Log`, which calls the table of its provider. The log of the engine, which writes every record to the log of the platform, the recent log of the debug tools and the sinks that plugins add.
class LogClient final {
  public:
    // How serious a record is.
    enum class Level : std::uint32_t {
        Debug,
        Info,
        Warning,
        Error,
    };

    // One record of the log.
    struct Record {
        LogClient::Level level{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreLogRecord toC(const Record& value) noexcept {
            HaylenCoreLogRecord result{};
            result.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
            result.header.next = value.next;
            result.level = static_cast<std::uint32_t>(value.level);
            result.message = core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Record fromC(const HaylenCoreLogRecord& value) noexcept {
            Record result;
            result.level = static_cast<LogClient::Level>(value.level);
            result.message = core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // Chains to a record the plugin that writes it, whose id the log puts in brackets in front of the message.
    struct Context {
        std::string_view plugin{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreLogContext toC(const Context& value) noexcept {
            HaylenCoreLogContext result{};
            result.header.type = HAYLEN_CORE_LOG_CONTEXT_TYPE;
            result.header.next = value.next;
            result.plugin = core::ContractValues::toC(value.plugin);
            return result;
        }
        [[nodiscard]] static Context fromC(const HaylenCoreLogContext& value) noexcept {
            Context result;
            result.plugin = core::ContractValues::fromC(value.plugin);
            result.next = value.header.next;
            return result;
        }
    };

    // How a sink receives the records.
    struct SinkOptions {
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreLogSinkOptions toC(const SinkOptions& value) noexcept {
            HaylenCoreLogSinkOptions result{};
            result.header.type = HAYLEN_CORE_LOG_SINK_OPTIONS_TYPE;
            result.header.next = value.next;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static SinkOptions fromC(const HaylenCoreLogSinkOptions& value) noexcept {
            SinkOptions result;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Log";

    LogClient() = default;
    explicit LogClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreLogTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void write(const LogClient::Record& record) const {
        const HaylenCoreLogRecord recordValue = LogClient::Record::toC(record);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, &recordValue, failure.getError());
        failure.check(code, kName, "write");
    }

    void addSink(HaylenCallback sink, const LogClient::SinkOptions& options) const {
        const HaylenCoreLogSinkOptions optionsValue = LogClient::SinkOptions::toC(options);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->addSink(self, sink, &optionsValue, failure.getError());
        failure.check(code, kName, "addSink");
    }

  private:
    const HaylenCoreLogTable* table = nullptr;
    void* self = nullptr;
};

template <> struct EnumNames<haylen::core::LogClient::Level> {
    using Value = haylen::core::LogClient::Level;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"debug", Value::Debug}, {"info", Value::Info}, {"warning", Value::Warning}, {"error", Value::Error}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
