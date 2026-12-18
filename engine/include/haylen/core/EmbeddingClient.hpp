// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `fd75ae4054ab8c39a5d6a109858788d9763e626a94b95ee27757c043e7d84a14`.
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
    // What the player reports about the app that plays.
    enum class ReportKind : std::uint32_t {
        Started,
        StartFailed,
        Stopped,
        FrameFinished,
    };

    // A launch phase of the process.
    enum class Phase : std::uint32_t {
        Early,
        Platform,
        Ready,
    };

    // How the player of the process starts, and what the runtime that drives it allows.
    struct Options {
        std::span<const HaylenString> arguments{};
        bool audioDevice{};
        bool keepsWindowAfterFailure{};
        bool overlaysEveryPackage{};
        bool canHaltFrames{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreEmbeddingOptions toC(const Options& value) noexcept {
            HaylenCoreEmbeddingOptions result{};
            result.header.type = HAYLEN_CORE_EMBEDDING_OPTIONS_TYPE;
            result.header.next = value.next;
            result.arguments = value.arguments.data();
            result.argumentsCount = value.arguments.size();
            result.audioDevice = value.audioDevice;
            result.keepsWindowAfterFailure = value.keepsWindowAfterFailure;
            result.overlaysEveryPackage = value.overlaysEveryPackage;
            result.canHaltFrames = value.canHaltFrames;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenCoreEmbeddingOptions& value) noexcept {
            Options result;
            result.arguments = value.argumentsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.arguments, value.argumentsCount);
            result.audioDevice = value.audioDevice;
            result.keepsWindowAfterFailure = value.keepsWindowAfterFailure;
            result.overlaysEveryPackage = value.overlaysEveryPackage;
            result.canHaltFrames = value.canHaltFrames;
            result.next = value.header.next;
            return result;
        }
    };

    // What the player tells the embedder about the app that plays. The empty screen of a player that the embedder stopped reports no start and no stop, while every frame reports its end.
    struct Report {
        EmbeddingClient::ReportKind kind{};
        std::string_view failure{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreEmbeddingReport toC(const Report& value) noexcept {
            HaylenCoreEmbeddingReport result{};
            result.header.type = HAYLEN_CORE_EMBEDDING_REPORT_TYPE;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.failure = core::ContractValues::toC(value.failure);
            return result;
        }
        [[nodiscard]] static Report fromC(const HaylenCoreEmbeddingReport& value) noexcept {
            Report result;
            result.kind = static_cast<EmbeddingClient::ReportKind>(value.kind);
            result.failure = core::ContractValues::fromC(value.failure);
            result.next = value.header.next;
            return result;
        }
    };

    // How a listener hears the reports.
    struct ListenOptions {
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreEmbeddingListenOptions toC(const ListenOptions& value) noexcept {
            HaylenCoreEmbeddingListenOptions result{};
            result.header.type = HAYLEN_CORE_EMBEDDING_LISTEN_OPTIONS_TYPE;
            result.header.next = value.next;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static ListenOptions fromC(const HaylenCoreEmbeddingListenOptions& value) noexcept {
            ListenOptions result;
            result.owner = value.owner;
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

    void listen(HaylenCallback listener, const EmbeddingClient::ListenOptions& options) const {
        const HaylenCoreEmbeddingListenOptions optionsValue = EmbeddingClient::ListenOptions::toC(options);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, listener, &optionsValue, failure.getError());
        failure.check(code, kName, "listen");
    }

    [[nodiscard]] std::int32_t getExitStatus() const noexcept {
        return table->getExitStatus(self);
    }

  private:
    const HaylenCoreEmbeddingTable* table = nullptr;
    void* self = nullptr;
};

template <> struct EnumNames<haylen::core::EmbeddingClient::ReportKind> {
    using Value = haylen::core::EmbeddingClient::ReportKind;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"started", Value::Started}, {"startFailed", Value::StartFailed}, {"stopped", Value::Stopped}, {"frameFinished", Value::FrameFinished}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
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
