#include "haylen/platform/Bridge.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/JsonBytes.hpp"
#include "haylen/core/Log.hpp"
#include "platform/BridgeRelay.hpp"
#include "varn/dataview/DataViewJson.h"

namespace haylen::platform {

const Bridge::EmitOptions Bridge::kDefaultEmitOptions{};

bool Bridge::Mailbox::post(std::function<void()> task) const {
    const std::shared_ptr<Inbox> target = inbox.lock();
    if (!target) {
        return false;
    }

    const std::scoped_lock lock(target->mutex);
    target->arrivals.emplace_back(std::move(task));
    return true;
}

Bridge::Bridge(BridgeRelay& relay, Dispatcher native, Canceller nativeCancel) : callIds(relay), dispatcher(std::move(native)), canceller(std::move(nativeCancel)) {
    if (!dispatcher || !canceller) {
        throw std::invalid_argument("The platform bridge needs a native dispatcher and a canceller.");
    }
}

Bridge::~Bridge() {
    for (const auto& [id, entry] : pending) {
        if (entry.native) {
            canceller(id, entry.method);
        }
    }
}

void Bridge::HandlerEntry::disconnect() {
    if (bridge == nullptr) {
        return;
    }

    const auto found = bridge->handlers.find(method);
    if (found != bridge->handlers.end() && found->second.get() == this) {
        bridge->handlers.erase(found);
    }

    bridge = nullptr;
}

core::Connection Bridge::addHandler(std::string method, Handler handler, core::Lifetime owner) {
    if (method.empty() || !handler) {
        throw std::invalid_argument("A platform handler needs a method name and a function.");
    }

    auto entry = std::make_shared<HandlerEntry>();
    entry->bridge = this;
    entry->method = method;
    entry->handler = std::move(handler);
    entry->owner = std::move(owner);

    std::shared_ptr<HandlerEntry>& registered = handlers[std::move(method)];
    if (registered) {
        registered->bridge = nullptr;
    }

    registered = entry;
    return core::Connection(entry);
}

bool Bridge::hasHandler(std::string_view method) const {
    const auto found = handlers.find(std::string(method));
    return found != handlers.end() && found->second->isConnected() && !found->second->blocked;
}

std::uint64_t Bridge::call(std::string_view method, const Payload& params, Callback callback, std::optional<std::chrono::steady_clock::duration> timeout, core::Lifetime owner) {
    if (method.empty()) {
        throw std::invalid_argument("A platform call needs a method name.");
    }

    core::JsonBytes::validate(params.json, params.buffers.size());
    const std::vector<varn::dataview::DataView> views = varn::dataview::DataViewJson::acquire(params.json);
    const std::uint64_t id = callIds.takeCallId();
    Pending entry{.callback = owner.guard(std::move(callback)), .method = std::string(method), .native = !hasHandler(method)};
    if (timeout) {
        entry.deadline = std::chrono::steady_clock::now() + *timeout;
    }

    pending.emplace(id, std::move(entry));

    // A handler that throws leaves no call behind, and its exception reaches the caller.
    // clang-format off
    try {
        start(id, method, params, views, [shared = std::weak_ptr<Inbox>(inbox), id](Result result) {
            if (result.isOk()) {
                result = attach(std::move(result).getValue());
            }

            if (const std::shared_ptr<Inbox> alive = shared.lock()) {
                const std::scoped_lock lock(alive->mutex);
                alive->arrivals.emplace_back(Completion{id, std::move(result)});
            }
        });
    } catch (...) {
        pending.erase(id);
        throw;
    }
    // clang-format on
    return id;
}

void Bridge::send(std::string_view method, const Payload& params) {
    if (method.empty()) {
        throw std::invalid_argument("A platform call needs a method name.");
    }

    core::JsonBytes::validate(params.json, params.buffers.size());
    start(callIds.takeCallId(), method, params, varn::dataview::DataViewJson::acquire(params.json), [](const Result&) {});
}

void Bridge::start(std::uint64_t id, std::string_view method, const Payload& params, std::span<const varn::dataview::DataView> views, Reply reply) {
    auto found = handlers.find(std::string(method));
    if (found != handlers.end() && found->second->owner.isEnded()) {
        found->second->bridge = nullptr;
        handlers.erase(found);
        found = handlers.end();
    }

    if (found == handlers.end() || found->second->blocked) {
        dispatcher(id, method, params.json.dump(), params.buffers, views);
        return;
    }

    const std::shared_ptr<const HandlerEntry> entry = found->second;
    entry->handler(params, std::move(reply));
}

bool Bridge::cancel(std::uint64_t id) {
    const auto found = pending.find(id);
    if (found == pending.end()) {
        return false;
    }

    Pending entry = std::move(found->second);
    pending.erase(found);

    if (entry.native) {
        canceller(id, entry.method);
    }

    cancelled.emplace_back(std::move(entry.callback), core::Failure{.code = "cancelled", .message = std::format("The platform call \"{}\" was cancelled.", entry.method)});
    return true;
}

core::Connection Bridge::on(const std::string& event, std::function<void(const Payload&)> listener, core::Lifetime owner) {
    auto& signal = signals[event];
    if (!signal) {
        signal = std::make_unique<core::Signal<const Payload&>>();
    }

    return signal->connect(std::move(listener), {.owner = std::move(owner)});
}

void Bridge::resolve(std::uint64_t id, bool ok, std::string_view resultJson, std::vector<std::vector<std::byte>> buffers) {
    Result result = parseResult(ok, resultJson, std::move(buffers));
    const std::scoped_lock lock(inbox->mutex);
    inbox->arrivals.emplace_back(Completion{id, std::move(result)});
}

void Bridge::emit(std::string_view event, std::string_view payloadJson, std::vector<std::vector<std::byte>> buffers, const EmitOptions& options) {
    core::Json payload = payloadJson.empty() ? core::Json(nullptr) : core::Json::parse(payloadJson, nullptr, false);
    if (payload.is_discarded()) {
        core::Log::error("The platform event \"{}\" carried invalid JSON and was dropped.", event);
        return;
    }

    try {
        core::JsonBytes::validate(payload, buffers.size());
    } catch (const std::invalid_argument& error) {
        core::Log::error("The platform event \"{}\" was dropped. {}", event, error.what());
        return;
    }

    Result arrived = attach({.json = std::move(payload), .buffers = std::move(buffers)});
    if (!arrived.isOk()) {
        core::Log::error("The platform event \"{}\" was dropped. {}", event, arrived.getFailure().message);
        return;
    }

    const std::scoped_lock lock(inbox->mutex);
    inbox->arrivals.emplace_back(NativeEvent{.name = std::string(event), .payload = std::move(arrived).getValue(), .options = options});
}

Bridge::Mailbox Bridge::getMailbox() const {
    return Mailbox(inbox);
}

// Replies, native events and posted work reach the app in the order they arrived, after the retained events that listeners connected since the last pump wait for. A listener or a callback that fails keeps none of the others waiting, and its failure leaves the pump once everything arrived.
bool Bridge::pump() {
    std::vector<Arrival> arrivals;
    {
        const std::scoped_lock lock(inbox->mutex);
        arrivals.swap(inbox->arrivals);
    }

    std::vector<std::string> waiting;
    waiting.reserve(retained.size());
    for (const auto& [name, payloads] : retained) {
        waiting.push_back(name);
    }

    core::FailureList failures;
    bool delivered = !arrivals.empty() || !cancelled.empty();
    for (const std::string& name : waiting) {
        delivered = deliverRetained(name, failures) || delivered;
    }

    for (Arrival& arrival : gather(std::move(arrivals))) {
        if (auto* completion = std::get_if<Completion>(&arrival)) {
            failures.attempt([this, completion] { complete(*completion); });
        } else if (auto* event = std::get_if<NativeEvent>(&arrival)) {
            deliver(*event, failures);
        } else {
            failures.attempt(std::get<std::function<void()>>(arrival));
        }
    }

    for (auto& [callback, result] : std::exchange(cancelled, {})) {
        if (callback) {
            failures.attempt([&callback, &result] { callback(std::move(result)); });
        }
    }

    delivered = expireCalls(failures) || delivered;
    failures.raise();
    return delivered;
}

// A reply for a call this bridge never made, or already settled, belongs to nobody and is dropped.
void Bridge::complete(Completion& completion) {
    const auto found = pending.find(completion.id);
    if (found == pending.end()) {
        return;
    }

    Callback callback = std::move(found->second.callback);
    pending.erase(found);

    if (callback) {
        callback(std::move(completion.result));
    }
}

// A signal still counts the listeners whose owner ended until its next emit, and a retained event waits instead of going to them.
core::Signal<const Bridge::Payload&>* Bridge::findHeard(const std::string& event) const {
    const auto found = signals.find(event);
    if (found == signals.end() || found->second->size() == found->second->getStaleCount()) {
        return nullptr;
    }

    return found->second.get();
}

void Bridge::deliver(NativeEvent& event, core::FailureList& failures) {
    deliverRetained(event.name, failures);
    if (core::Signal<const Payload&>* signal = findHeard(event.name)) {
        failures.add(signal->emitCollecting(event.payload));
        return;
    }

    if (event.options.retain) {
        std::deque<Payload>& payloads = retained[event.name];
        if (payloads.size() == kRetainedLimit) {
            payloads.pop_front();
        }

        payloads.push_back(std::move(event.payload));
    }
}

// A batch keeps its buffers in the order of its events, so each event moves its references behind the buffers of the events before it. A batch is retained when any of its events is. Arrivals without a batched event stay as they came, without the table of batches, which some standard libraries allocate even while it is empty.
std::vector<Bridge::Arrival> Bridge::gather(std::vector<Arrival> arrivals) {
    // clang-format off
    const bool batched = std::ranges::any_of(arrivals, [](const Arrival& arrival) {
        const auto* event = std::get_if<NativeEvent>(&arrival);
        return event != nullptr && event->options.batched;
    });
    // clang-format on
    if (!batched) {
        return arrivals;
    }

    std::vector<Arrival> gathered;
    gathered.reserve(arrivals.size());
    std::unordered_map<std::string, std::size_t> batches;
    for (Arrival& arrival : arrivals) {
        auto* event = std::get_if<NativeEvent>(&arrival);
        if (event == nullptr || !event->options.batched) {
            gathered.push_back(std::move(arrival));
            continue;
        }

        const auto [found, created] = batches.try_emplace(event->name, gathered.size());
        if (created) {
            gathered.emplace_back(NativeEvent{.name = event->name, .payload = {.json = core::Json::array()}, .options = event->options});
        }

        auto& batch = std::get<NativeEvent>(gathered[found->second]);
        core::JsonBytes::shift(event->payload.json, batch.payload.buffers.size());
        batch.payload.json.push_back(std::move(event->payload.json));
        std::ranges::move(event->payload.buffers, std::back_inserter(batch.payload.buffers));
        std::ranges::move(event->payload.views, std::back_inserter(batch.payload.views));
        batch.options.retain = batch.options.retain || event->options.retain;
    }

    return gathered;
}

bool Bridge::deliverRetained(const std::string& name, core::FailureList& failures) {
    const auto queued = retained.find(name);
    // Listeners may connect to other events while they run, which moves the entries of the signal table but never the signals.
    core::Signal<const Payload&>* signal = findHeard(name);
    if (queued == retained.end() || signal == nullptr) {
        return false;
    }

    const std::deque<Payload> payloads = std::move(queued->second);
    retained.erase(queued);

    for (const Payload& payload : payloads) {
        failures.add(signal->emitCollecting(payload));
    }

    return true;
}

// A list that a batch became waits as one event, so it goes on without the flag that would put it into a list again, while the events that no pump took yet keep theirs.
std::vector<Bridge::NativeEvent> Bridge::takeUnheard() {
    std::vector<NativeEvent> unheard;
    for (auto& [name, payloads] : std::exchange(retained, {})) {
        for (Payload& payload : payloads) {
            unheard.push_back({.name = name, .payload = std::move(payload), .options = {.retain = true}});
        }
    }

    // clang-format off
    const std::scoped_lock lock(inbox->mutex);
    std::erase_if(inbox->arrivals, [&unheard](Arrival& arrival) {
        auto* event = std::get_if<NativeEvent>(&arrival);
        const bool retains = event != nullptr && event->options.retain;
        if (retains) {
            unheard.push_back(std::move(*event));
        }

        return retains;
    });
    // clang-format on
    return unheard;
}

std::size_t Bridge::getPendingCallCount() const {
    return pending.size() + cancelled.size();
}

bool Bridge::expireCalls(core::FailureList& failures) {
    const auto now = std::chrono::steady_clock::now();
    std::vector<std::uint64_t> overdue;
    for (const auto& [id, entry] : pending) {
        if (entry.deadline && *entry.deadline <= now) {
            overdue.push_back(id);
        }
    }

    for (const std::uint64_t id : overdue) {
        const auto found = pending.find(id);
        if (found == pending.end()) {
            continue;
        }

        Pending entry = std::move(found->second);
        pending.erase(found);

        if (entry.native) {
            canceller(id, entry.method);
        }

        if (entry.callback) {
            failures.attempt([&entry] { entry.callback(core::Failure{.code = "timeout", .message = std::format("The platform call \"{}\" timed out.", entry.method)}); });
        }
    }

    return !overdue.empty();
}

// A failed call carries a plain message or an object with `message`, `code` and `data`, and any other payload still fails with a message.
core::Failure Bridge::readFailure(core::Json payload) {
    if (payload.is_string()) {
        return {.message = payload.get<std::string>()};
    }

    core::Failure error{.message = "The native platform call failed without a message."};
    if (!payload.is_object()) {
        return error;
    }

    if (const auto message = payload.find("message"); message != payload.end() && message->is_string()) {
        error.message = message->get<std::string>();
    }

    if (const auto code = payload.find("code"); code != payload.end() && (code->is_string() || code->is_number())) {
        error.code = code->is_string() ? code->get<std::string>() : code->dump();
    }

    if (const auto data = payload.find("data"); data != payload.end()) {
        error.data = std::move(*data);
    }

    return error;
}

std::chrono::steady_clock::duration Bridge::makeTimeout(double seconds, std::string_view subject) {
    constexpr std::chrono::duration<double> kLongest = kMaxTimeout;
    if (!std::isfinite(seconds) || seconds <= 0.0 || seconds > kLongest.count()) {
        throw std::invalid_argument(std::format("The timeout of {} is a positive number of seconds, at most a year.", subject));
    }

    return std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(seconds));
}

Bridge::Result Bridge::parseResult(bool ok, std::string_view json, std::vector<std::vector<std::byte>> buffers) {
    core::Json parsed = json.empty() ? core::Json(nullptr) : core::Json::parse(json, nullptr, false);
    if (parsed.is_discarded()) {
        return core::Failure{.code = "invalidJson", .message = "The platform returned invalid JSON."};
    }

    if (!ok) {
        return readFailure(std::move(parsed));
    }

    try {
        core::JsonBytes::validate(parsed, buffers.size());
    } catch (const std::invalid_argument& error) {
        return core::Failure{.code = "invalidBytes", .message = error.what()};
    }

    return attach({.json = std::move(parsed), .buffers = std::move(buffers)});
}

Bridge::Result Bridge::attach(Payload payload) {
    try {
        payload.views = varn::dataview::DataViewJson::acquire(payload.json);
    } catch (const std::invalid_argument& error) {
        return core::Failure{.code = "invalidView", .message = error.what()};
    }

    return payload;
}

} // namespace haylen::platform
