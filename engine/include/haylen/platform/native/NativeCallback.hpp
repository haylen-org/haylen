#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <variant>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/native/NativeSignature.hpp"

namespace haylen::platform {

// A C function pointer that native code may call from any thread and that runs a function of the app on the frame thread through the receiver of its link. It copies the arguments, so the Lua function may run after native code returned. The native libraries of the process keep it until `NativeLibraries::releaseCallback`, because native code may still call it after the app stopped, when the call does nothing.
class NativeCallback final {
  public:
    enum class Thread : std::uint8_t {
        // Every call waits for the next frame, whichever thread made it.
        Any,
        // A call on the frame thread runs at once, and a call from another thread waits for the next frame.
        Frame,
    };

    using Value = std::variant<std::monostate, bool, std::int64_t, double, void*, std::string>;

    // What runs the calls of native code on the frame thread, such as the functions of the scripts of the app that made the callbacks.
    class Receiver {
      public:
        virtual ~Receiver() = default;

        // Runs the callback of the id with the copied arguments.
        virtual void deliver(std::uint64_t id, const std::vector<Value>& values) = 0;

        // Reports a call of the callback of the id whose arguments could not be read.
        virtual void fail(std::uint64_t id, const std::string& message) = 0;
    };

    // Where calls go: the receiver of the app that created the callback, while it runs, and the mailbox of its bridge.
    struct Link {
        std::weak_ptr<Receiver> owner;
        Bridge::Mailbox mailbox;
        std::thread::id frameThread;
        std::uint64_t id = 0;
    };

    // Throws `std::runtime_error` where the platform has no native code, such as the browser.
    [[nodiscard]] static std::shared_ptr<NativeCallback> create(NativeSignature signature, Thread thread, Link link);

    NativeCallback(const NativeCallback&) = delete;
    NativeCallback& operator=(const NativeCallback&) = delete;
    ~NativeCallback();

    [[nodiscard]] void* getAddress() const noexcept {
        return address;
    }
    [[nodiscard]] std::uint64_t getId() const noexcept {
        return link.id;
    }

  private:
    struct Closure;

    NativeCallback(NativeSignature value, Thread mode, Link target);

    // Runs on the thread of native code with the arguments as libffi passes them.
    static void invoke(void* data, void** arguments);

    [[nodiscard]] static std::int64_t readInteger(const void* argument, const NativeSignature::Parameter& parameter);

    // Copies the arguments, or describes why they cannot be read.
    [[nodiscard]] std::vector<Value> read(void** arguments, std::string& failure) const;
    void deliver(std::vector<Value> values, std::string failure) const;

    NativeSignature signature;
    Thread thread = Thread::Any;
    Link link;
    std::unique_ptr<Closure> closure;
    void* address = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::NativeCallback::Thread> : EnumTable<haylen::platform::NativeCallback::Thread> {
    static constexpr std::array<Entry, 2> kNames{{{"any", Value::Any}, {"frame", Value::Frame}}};
};

} // namespace haylen::core
