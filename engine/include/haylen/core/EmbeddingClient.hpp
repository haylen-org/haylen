// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `1141971abaa2b3b03f006635dae0d6714a09df5d215c2d61d60c9e1209c30a3a`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Embedding`, which calls the table of its provider. The player of the process, which a platform runtime drives: it runs the launch phases, plays the package that the command line names or the bundled one, replaces the running app whenever a package restarts it, launches and returns from other apps, and plays one frame whenever the runtime asks. Every runtime of the engine and of a port calls it, and the events and the state of the platform reach the engine through the services of the platform.
class EmbeddingClient final {
  public:
    // A launch phase of the process.
    enum class Phase : std::uint32_t {
        Early,
        Platform,
        Ready,
    };

    // How the player of the process starts.
    struct Options {
        std::span<const HaylenString> arguments{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreEmbeddingOptions toC(const Options& value) noexcept {
            HaylenCoreEmbeddingOptions result{};
            result.header.type = HAYLEN_CORE_EMBEDDING_OPTIONS_TYPE;
            result.header.next = value.next;
            result.arguments = value.arguments.data();
            result.argumentsCount = value.arguments.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenCoreEmbeddingOptions& value) noexcept {
            Options result;
            result.arguments = value.argumentsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.arguments, value.argumentsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Embedding";

    EmbeddingClient() = default;
    explicit EmbeddingClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreEmbeddingTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool launch(EmbeddingClient::Phase phase) const noexcept {
        return table->launch(self, static_cast<std::uint32_t>(phase));
    }

    void create(const EmbeddingClient::Options& options) const {
        const HaylenCoreEmbeddingOptions optionsValue = EmbeddingClient::Options::toC(options);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, &optionsValue, failure.getError());
        failure.check(code, kName, "create");
    }

    void start() const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->start(self, failure.getError());
        failure.check(code, kName, "start");
    }

    void frame(double seconds) const noexcept {
        table->frame(self, seconds);
    }

    void suspend() const noexcept {
        table->suspend(self);
    }

    void resume() const noexcept {
        table->resume(self);
    }

    void destroy() const noexcept {
        table->destroy(self);
    }

    void shutdown() const noexcept {
        table->shutdown(self);
    }

    [[nodiscard]] std::int32_t getExitStatus() const noexcept {
        return table->getExitStatus(self);
    }

  private:
    const HaylenCoreEmbeddingTable* table = nullptr;
    void* self = nullptr;
};

template <> struct EnumNames<haylen::core::EmbeddingClient::Phase> {
    using Value = haylen::core::EmbeddingClient::Phase;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"early", Value::Early}, {"platform", Value::Platform}, {"ready", Value::Ready}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
