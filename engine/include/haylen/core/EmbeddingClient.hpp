// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `748a36ea44d697519e3e9c9028a669f4fa7a69c884458a3aff8811b33f332f36`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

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
        DeviceChanged,
    };

    // A launch phase of the process.
    enum class Phase : std::uint32_t {
        Early,
        Platform,
        Ready,
    };

    // How the player of the process starts, and what the runtime that drives it allows.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_CORE_EMBEDDING_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Embedding.Options";

        std::span<const HaylenString> arguments{};
        bool audioDevice{};
        bool keepsWindowAfterFailure{};
        bool overlaysEveryPackage{};
        bool canHaltFrames{};
        bool unseen{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreEmbeddingOptions toC(const Options& value) noexcept {
            HaylenCoreEmbeddingOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.arguments = value.arguments.data();
            result.argumentsCount = value.arguments.size();
            result.audioDevice = value.audioDevice;
            result.keepsWindowAfterFailure = value.keepsWindowAfterFailure;
            result.overlaysEveryPackage = value.overlaysEveryPackage;
            result.canHaltFrames = value.canHaltFrames;
            result.unseen = value.unseen;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenCoreEmbeddingOptions& value) noexcept {
            Options result;
            result.arguments = value.argumentsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.arguments, value.argumentsCount);
            result.audioDevice = value.audioDevice;
            result.keepsWindowAfterFailure = value.keepsWindowAfterFailure;
            result.overlaysEveryPackage = value.overlaysEveryPackage;
            result.canHaltFrames = value.canHaltFrames;
            result.unseen = value.unseen;
            result.next = value.header.next;
            return result;
        }
    };

    // What the player tells the embedder about the app that plays. The empty screen of a player that the embedder stopped reports no start and no stop, while every frame reports its end.
    struct Report {
        static constexpr std::uint64_t kType = HAYLEN_CORE_EMBEDDING_REPORT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Embedding.Report";

        EmbeddingClient::ReportKind kind{};
        std::string_view failure{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreEmbeddingReport toC(const Report& value) noexcept {
            HaylenCoreEmbeddingReport result{};
            result.header.type = kType;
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
        static constexpr std::uint64_t kType = HAYLEN_CORE_EMBEDDING_LISTEN_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Embedding.ListenOptions";

        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreEmbeddingListenOptions toC(const ListenOptions& value) noexcept {
            HaylenCoreEmbeddingListenOptions result{};
            result.header.type = kType;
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

template <> struct EnumNames<haylen::core::EmbeddingClient::ReportKind> : EnumTable<haylen::core::EmbeddingClient::ReportKind> {
    static constexpr std::array<Entry, 5> kNames{{{"started", Value::Started}, {"startFailed", Value::StartFailed}, {"stopped", Value::Stopped}, {"frameFinished", Value::FrameFinished}, {"deviceChanged", Value::DeviceChanged}}};
};

template <> struct EnumNames<haylen::core::EmbeddingClient::Phase> : EnumTable<haylen::core::EmbeddingClient::Phase> {
    static constexpr std::array<Entry, 3> kNames{{{"early", Value::Early}, {"platform", Value::Platform}, {"ready", Value::Ready}}};
};

} // namespace haylen::core
