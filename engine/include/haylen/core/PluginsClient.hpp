// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `bbb32a7aa034dac18f50cded0c713a60b0057670076886358fc63b7af9f63e32`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Plugins`, which calls the table of its provider. The plugins of the plugin set of the process and of the engine, in the order they start.
class PluginsClient final {
  public:
    // Whether a plugin starts with each engine or once for the process.
    enum class Scope : std::uint32_t {
        Engine,
        Process,
    };

    // What the plugin set knows of a plugin, whose texts stay valid while its engine lives, or while the process lives for a plugin of the process.
    struct Info {
        static constexpr std::uint64_t kType = HAYLEN_CORE_PLUGINS_INFO_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Plugins.Info";

        std::string_view id{};
        std::string_view name{};
        std::string_view version{};
        PluginsClient::Scope scope{};
        bool started{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCorePluginsInfo toC(const Info& value) noexcept {
            HaylenCorePluginsInfo result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = core::ContractValues::toC(value.id);
            result.name = core::ContractValues::toC(value.name);
            result.version = core::ContractValues::toC(value.version);
            result.scope = static_cast<std::uint32_t>(value.scope);
            result.started = value.started;
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenCorePluginsInfo& value) noexcept {
            Info result;
            result.id = core::ContractValues::fromC(value.id);
            result.name = core::ContractValues::fromC(value.name);
            result.version = core::ContractValues::fromC(value.version);
            result.scope = static_cast<PluginsClient::Scope>(value.scope);
            result.started = value.started;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Plugins";

    PluginsClient() = default;
    explicit PluginsClient(HaylenObject object) noexcept : table(static_cast<const HaylenCorePluginsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint32_t getCount() const noexcept {
        return table->getCount(self);
    }

    [[nodiscard]] PluginsClient::Info describe(std::uint32_t index) const {
        HaylenCorePluginsInfo result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, index, &result, failure.getError());
        failure.check(code, kName, "describe");
        return PluginsClient::Info::fromC(result);
    }

  private:
    const HaylenCorePluginsTable* table = nullptr;
    void* self = nullptr;
};

template <> struct EnumNames<haylen::core::PluginsClient::Scope> : EnumTable<haylen::core::PluginsClient::Scope> {
    static constexpr std::array<Entry, 2> kNames{{{"engine", Value::Engine}, {"process", Value::Process}}};
};

} // namespace haylen::core
