#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Signal.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::core {
class FailureList;
}

namespace haylen::platform {

class BridgeRelay;

// Request and event channel between the app and native code. Parameters, results and events are JSON with byte buffers next to it and data views that it names by token. Results, events and work that native code posts always reach the frame thread in `pump`. Call ids come from the relay of the process, so a reply that arrives after the app restarted never answers a call of the new app.
class Bridge final {
    struct Inbox;

  public:
    // How many retained events of one name wait for a listener. A newer one drops the oldest.
    static constexpr std::size_t kRetainedLimit = 32;

    // The longest timeout of a call or of a screen, which the clock of the deadlines always counts.
    static constexpr std::chrono::hours kMaxTimeout{24 * 365};

    // JSON with the byte buffers it refers to as `{"$bytes": N}`, so binary data such as images and audio never turns into text, and the data views that its tokens name, which the bridge fills at every boundary so the payload keeps them alive for as long as it lives.
    struct Payload {
        core::Json json;
        std::vector<std::vector<std::byte>> buffers{};
        std::vector<varn::dataview::DataView> views{};
    };

    // The answer of a call. The failure holds the code, the sentence and the data that native code sent, a code that is a number as its digits, and the code `failed` when it sent none. The bridge fails calls itself with the codes `timeout` and `cancelled`.
    using Result = core::Result<Payload>;

    // How a native event reaches the listeners of its name. A retained event that nothing listens to waits for the first listener. The batched events of a name that arrive in one frame reach the listeners once, as one event whose JSON lists theirs in order, such as the readings of a sensor.
    struct EmitOptions {
        bool retain = false;
        bool batched = false;
    };

    // An event that native code sent.
    struct NativeEvent {
        std::string name;
        Payload payload;
        EmitOptions options;
    };

    // Queues work for the frame thread from any thread. The work runs in `pump`, and it is dropped once the bridge is gone, so it must not own Lua values.
    class Mailbox final {
      public:
        // Returns `false` when the bridge is gone and the work was dropped.
        bool post(std::function<void()> task) const;

      private:
        friend class Bridge;

        explicit Mailbox(std::weak_ptr<Inbox> target) : inbox(std::move(target)) {}

        std::weak_ptr<Inbox> inbox;
    };

    using Callback = std::function<void(Result)>;
    using Reply = std::function<void(Result)>;
    using Handler = std::function<void(const Payload& params, Reply reply)>;
    // Native code takes its own reference to each view while the dispatcher runs, since the views live only until it returns.
    using Dispatcher = std::function<void(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views)>;
    using Canceller = std::function<void(std::uint64_t id, std::string_view method)>;

    // The relay numbers the calls, the dispatcher hands them to native code, and the canceller tells native code that the app no longer waits for one.
    Bridge(BridgeRelay& relay, Dispatcher native, Canceller nativeCancel);

    // Tells native code of every call that is still pending that nobody waits for it anymore, so a restarted app inherits no work of the app before it.
    ~Bridge();

    Bridge(const Bridge&) = delete;
    Bridge& operator=(const Bridge&) = delete;

    // Handlers added in C++ take precedence over the native dispatcher for their method, until the connection that it returns ends, its owner ends or a later registration of the method replaces them. A blocked handler leaves its method to native code, and so does one whose owner ended, which leaves the bridge the next time its method is called. Their reply may come later from any thread, even after the bridge is gone.
    core::Connection addHandler(std::string method, Handler handler, core::Lifetime owner = {});
    [[nodiscard]] bool hasHandler(std::string_view method) const;

    // A call with a timeout fails with the code `timeout` when no answer arrived in time, and native code hears that it was given up. The end of the owner drops the answer. The caller keeps the views of the parameters alive until the call returns. Throws `std::invalid_argument` for an empty method name, parameters that refer to a buffer they lack, or a token that names no live view.
    std::uint64_t call(std::string_view method, const Payload& params, Callback callback, std::optional<std::chrono::steady_clock::duration> timeout = std::nullopt, core::Lifetime owner = {});

    // Calls a method whose answer nobody needs. Nothing waits for it, it never counts as pending, and its answer is dropped.
    void send(std::string_view method, const Payload& params);

    // Fails a pending call with the code `cancelled` at the next pump and tells native code, and returns `false` when the call already settled.
    bool cancel(std::uint64_t id);

    // Listens to a native event until the connection ends, or until the lifetime of the owner, when one is given, ended.
    core::Connection on(const std::string& event, std::function<void(const Payload&)> listener, core::Lifetime owner = {});

    // Thread-safe entry points for native code, which move the buffers into the queue of the bridge without copying them and take a reference to every view that the tokens of the JSON name, so the sender keeps its views alive only until the entry point returns. A failed call carries a message string or an object with `message`, `code` and `data`. JSON that refers to a buffer it lacks fails the call with the code `invalidBytes`, a token that names no live view fails it with the code `invalidView`, and both drop the event with an error in the log. An event that nothing listens to is dropped, unless it is retained: then it waits until a listener of its name connects, which receives the waiting events in order at the next pump.
    void resolve(std::uint64_t id, bool ok, std::string_view resultJson, std::vector<std::vector<std::byte>> buffers = {});
    void emit(std::string_view event, std::string_view payloadJson, std::vector<std::vector<std::byte>> buffers = {}, const EmitOptions& options = kDefaultEmitOptions);
    [[nodiscard]] Mailbox getMailbox() const;

    // Delivers what arrived since the last pump and fails the calls whose time ran out, and returns whether it delivered or failed anything. A listener or a callback that throws keeps none of the others from hearing theirs, and the pump throws the first failure at its end.
    bool pump();

    // Returns the retained events that nothing heard, those of one name in the order they came, and keeps none, so the relay hands them to the app when it starts again.
    [[nodiscard]] std::vector<NativeEvent> takeUnheard();
    [[nodiscard]] std::size_t getPendingCallCount() const;

    // The timeout of a count of seconds that code of the app gives. Throws `std::invalid_argument` for a count that is not positive or passes `kMaxTimeout`, with a sentence that names the subject, such as `a bridge call`.
    [[nodiscard]] static std::chrono::steady_clock::duration makeTimeout(double seconds, std::string_view subject);

    // Reads an answer of native code the way `resolve` does: JSON that is not valid fails with the code `invalidJson`, JSON that refers to a buffer it lacks fails with the code `invalidBytes`, a token that names no live view fails with the code `invalidView`, and a failure keeps its message, code and data but drops its buffers and views.
    [[nodiscard]] static Result parseResult(bool ok, std::string_view json, std::vector<std::vector<std::byte>> buffers);

  private:
    struct Completion {
        std::uint64_t id = 0;
        Result result;
    };

    // A reply, a native event or posted work, which the pump hands over in the order they arrived.
    using Arrival = std::variant<Completion, NativeEvent, std::function<void()>>;

    // Arrivals wait here, shared with the replies of C++ handlers and with mailboxes so late native code never touches a destroyed bridge.
    struct Inbox {
        std::mutex mutex;
        std::vector<Arrival> arrivals;
    };

    // An added handler and the link of its connection, which ends once the handler is removed or replaced.
    struct HandlerEntry final : core::Connection::Link {
        Bridge* bridge = nullptr;
        std::string method{};
        Handler handler{};
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return bridge != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    struct Pending {
        Callback callback;
        std::string method;
        bool native = false;
        std::optional<std::chrono::steady_clock::time_point> deadline{};
    };

    static const EmitOptions kDefaultEmitOptions;

    [[nodiscard]] static core::Failure readFailure(core::Json payload);

    // The payload with its views filled from the tokens of its JSON, or why the payload is not valid.
    [[nodiscard]] static Result attach(Payload payload);

    // Gathers the batched events of each name into one event at the place of the first of them, whose JSON lists theirs in order.
    [[nodiscard]] static std::vector<Arrival> gather(std::vector<Arrival> arrivals);

    void complete(Completion& completion);
    void deliver(NativeEvent& event, core::FailureList& failures);
    // The signal of an event that a listener whose owner lives waits for, or null.
    [[nodiscard]] core::Signal<const Payload&>* findHeard(const std::string& event) const;

    // Runs the engine handler of the method, from a copy because it may register handlers itself, or hands the call to native code.
    void start(std::uint64_t id, std::string_view method, const Payload& params, std::span<const varn::dataview::DataView> views, Reply reply);

    // Delivers the retained events of a name once it has listeners, and keeps them otherwise.
    bool deliverRetained(const std::string& name, core::FailureList& failures);

    // Gives up the calls whose timeout passed and tells native code about each one.
    bool expireCalls(core::FailureList& failures);

    BridgeRelay& callIds;
    Dispatcher dispatcher;
    Canceller canceller;
    std::unordered_map<std::string, std::shared_ptr<HandlerEntry>> handlers;
    std::unordered_map<std::uint64_t, Pending> pending;
    std::vector<std::pair<Callback, Result>> cancelled;
    std::unordered_map<std::string, std::unique_ptr<core::Signal<const Payload&>>> signals;
    std::unordered_map<std::string, std::deque<Payload>> retained;
    std::shared_ptr<Inbox> inbox = std::make_shared<Inbox>();
};

} // namespace haylen::platform
