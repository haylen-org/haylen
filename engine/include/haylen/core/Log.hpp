#pragma once

#include <atomic>
#include <cstdint>
#include <format>
#include <functional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"

namespace varn::log {
enum class Level;
enum class Format;
} // namespace varn::log

namespace haylen::core {

// Engine logging routed through the Varn logger, so engine and script output share one console on every platform.
class Log final {
  public:
    enum class Level : std::uint8_t {
        Debug,
        Info,
        Warning,
        Error,
    };

    // How the platform log writes each line: as text, its time, its level and its message, or as one JSON object per line with `time`, `level`, `name` and `message`, which the collectors of logs of servers read field by field.
    enum class Format : std::uint8_t {
        Text,
        JsonLines,
    };

    // Listeners receive every printed line, from engine code and scripts alike, on whatever thread wrote it. They must not log, add listeners or remove listeners themselves. Once `removeListener` returns, the listener is never called again.
    using Listener = std::function<void(Level level, std::string_view line)>;

    // Names the source of the lines that the thread writes while the scope lives by the address of its owner, such as an embedded app whose engine runs, which a listener reads with `getSource` as it receives each line. Scopes nest, and a thread writes lines without a source outside of every scope.
    class Source final {
      public:
        explicit Source(const void* value) noexcept : outer(current) {
            current = value;
        }

        ~Source() {
            current = outer;
        }

        Source(const Source&) = delete;
        Source& operator=(const Source&) = delete;

      private:
        friend class Log;

        static inline thread_local const void* current = nullptr;
        const void* outer;
    };

    // The source of the lines that the calling thread writes now, which listeners read for the line they receive.
    [[nodiscard]] static const void* getSource() noexcept {
        return Source::current;
    }

    Log() = delete;

    static void setLevel(Level value) noexcept;
    [[nodiscard]] static Level getLevel() noexcept;
    static void write(Level level, std::string_view message);

    // The format of the lines of the platform log, which the files of the log and the listeners keep as text. It belongs to the process.
    static void setFormat(Format value) noexcept;
    [[nodiscard]] static Format getFormat() noexcept;

    static std::uint64_t addListener(Listener listener);
    static void removeListener(std::uint64_t id);

    template <typename... Args> static void debug(std::format_string<Args...> format, Args&&... args) {
        emit(Level::Debug, format, std::forward<Args>(args)...);
    }

    template <typename... Args> static void info(std::format_string<Args...> format, Args&&... args) {
        emit(Level::Info, format, std::forward<Args>(args)...);
    }

    template <typename... Args> static void warning(std::format_string<Args...> format, Args&&... args) {
        emit(Level::Warning, format, std::forward<Args>(args)...);
    }

    template <typename... Args> static void error(std::format_string<Args...> format, Args&&... args) {
        emit(Level::Error, format, std::forward<Args>(args)...);
    }

  private:
    struct Listeners;

    static constexpr Level kDefaultLevel = Level::Info;

    // The name of the log of the platform, which tags logcat on Android and is the category of the unified log on the Apple platforms, the same tag the Java side of the engine uses.
    static constexpr std::string_view kPlatformName = "haylen";

    // Varn's logger starts at `Debug`, so the engine default reaches it at startup and lines from Varn's own log module obey the same level.
    static std::atomic<Level> currentLevel;
    static std::atomic<Format> currentFormat;

    template <typename... Args> static void emit(Level messageLevel, std::format_string<Args...> format, Args&&... args) {
        if (messageLevel < getLevel()) {
            return;
        }

        write(messageLevel, std::format(format, std::forward<Args>(args)...));
    }

    [[nodiscard]] static Listeners& getListeners();
    [[nodiscard]] static Level applyDefaults();
    [[nodiscard]] static Level fromVarnLevel(varn::log::Level value) noexcept;
    [[nodiscard]] static varn::log::Level toVarnLevel(Level value) noexcept;
    [[nodiscard]] static varn::log::Format toVarnFormat(Format value) noexcept;
    static void dispatch(varn::log::Level level, std::string_view line);
};

template <> struct EnumNames<Log::Level> : EnumTable<Log::Level> {
    static constexpr std::array<Entry, 4> kNames{{{"debug", Value::Debug}, {"info", Value::Info}, {"warning", Value::Warning}, {"error", Value::Error}}};
};

template <> struct EnumNames<Log::Format> : EnumTable<Log::Format> {
    static constexpr std::array<Entry, 2> kNames{{{"text", Value::Text}, {"jsonLines", Value::JsonLines}}};
};

} // namespace haylen::core
