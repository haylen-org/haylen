#pragma once

#include <array>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <unordered_map>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LogProvider.hpp"
#include "haylen/core/ScopedConnection.hpp"

namespace haylen::core {

class LifetimesService;

// The provider of `haylen.core.Log`, which writes the records of plugins to the log of the engine, with the id of the plugin that a chained `Log.Context` names in front of the message, and hands every line of the log to the sinks of plugins until their owners end. A sink runs on the thread that writes the line, where no caller hears its failure, so the failure goes to the reporter, which hands it to the frame thread.
class LogService final : public LogProvider {
  public:
    using Reporter = std::function<void(std::exception_ptr failure)>;

    LogService(LifetimesService& owners, Reporter failures) noexcept : lifetimes(owners), report(std::move(failures)) {}
    ~LogService() override;

    LogService(const LogService&) = delete;
    LogService& operator=(const LogService&) = delete;

    void write(const LogClient::Record& record) override;
    void addSink(HaylenCallback sink, const LogClient::SinkOptions& options) override;
    [[nodiscard]] std::span<const std::uint64_t> getKnownChains() const noexcept override {
        return kChains;
    }

  private:
    static constexpr std::array<std::uint64_t, 1> kChains{HAYLEN_CORE_LOG_CONTEXT_TYPE};

    // A sink of a plugin, whose end action leaves its owner with it, so an owner that outlives the service never reaches it.
    struct Sink {
        std::shared_ptr<ContractCallback> callback;
        ScopedConnection ending{};
    };

    // Removes the sink from the log, so no line reaches it from then on, and releases its callback.
    void removeSink(std::uint64_t listener) noexcept;

    LifetimesService& lifetimes;
    Reporter report;
    std::mutex mutex;
    std::unordered_map<std::uint64_t, Sink> sinks;
};

} // namespace haylen::core
