#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Log.hpp"
#include "runtime/Owners.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::lua::core {

// The sinks that scripts add to the log with `log.addSink`. The log writes its lines on any thread, so each sink keeps the lines that arrive and hands them to its Lua function in one list once in each frame, on the frame thread. The module of the log holds the sinks, so every sink leaves the log before the Lua state closes.
class LogSinks final {
  public:
    LogSinks() = default;
    ~LogSinks();

    LogSinks(const LogSinks&) = delete;
    LogSinks& operator=(const LogSinks&) = delete;

    // Adds a sink that hears the lines of the level or above through the function until its connection or its owner ends.
    [[nodiscard]] haylen::core::Connection add(std::shared_ptr<const lua::Owners::Function> function, haylen::core::Log::Level level, haylen::core::Lifetime owner, haylen::core::JobSystem& jobs, lua_State* L);

    // Takes every sink out of the log.
    void clear() noexcept;

  private:
    class Sink final : public haylen::core::Connection::Link, public std::enable_shared_from_this<Sink> {
      public:
        struct Settings {
            std::shared_ptr<const lua::Owners::Function> function;
            haylen::core::Log::Level level = haylen::core::Log::Level::Debug;
            haylen::core::Lifetime owner;
            haylen::core::JobSystem* jobs = nullptr;
            lua_State* state = nullptr;
        };

        explicit Sink(Settings value) : settings(std::move(value)) {}

        // Joins the log, which calls the sink on the thread that writes each line from then on.
        void attach();

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return listener.has_value();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

      private:
        struct Line {
            haylen::core::Log::Level level = haylen::core::Log::Level::Debug;
            std::string message;
        };

        // Keeps a line on the thread that wrote it, and asks the frame thread for one delivery of the lines that wait.
        void receive(haylen::core::Log::Level line, std::string_view message);

        // Hands the lines that waited to the Lua function on the frame thread, and drops them while the sink is blocked.
        void deliver();

        Settings settings;
        std::optional<std::uint64_t> listener;
        bool blocked = false;

        // The lines that arrived since the last delivery, guarded by the mutex, and the list that the delivery hands over, which the frame thread alone reads.
        std::mutex mutex;
        std::vector<Line> pending;
        bool posted = false;
        std::vector<Line> delivering;
    };

    std::vector<std::shared_ptr<Sink>> sinks;
};

} // namespace haylen::lua::core
