#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::core {

// Publishes the events of the engine, its plugins and the app. Every event is a value of a type that the type registry holds as an event, a C++ type such as `Engine::WindowResized`, which C++ listens by and reads as it is, or a type that a plugin registers through the contract, whose fields the accessors of the type read. Scripts listen by the event name of the type, such as `windowResized`, and read the registered fields of the value. Listeners run by descending priority, can listen to one channel or to all of them, can filter events and can consume an event so later listeners skip it. Events are delivered at once on the frame thread, or queued from any thread and delivered at the end of the frame. An event of a C++ type reaches every listener even when one of them throws, and the first failure reaches the code that emitted it once the last listener ran. Emitting an event allocates nothing.
class EventBus final {
  public:
    class Event final {
      public:
        [[nodiscard]] const TypeDescriptor& getType() const noexcept {
            return *type;
        }
        [[nodiscard]] std::string_view getChannel() const noexcept {
            return channel;
        }

        // Returns the value the event carries, which is a value of the C++ type of the event, or the value that a scripting layer gives an event without a C++ type.
        [[nodiscard]] const void* getValue() const noexcept {
            return value;
        }

        // Returns the value when the event has the C++ type `T`, or null otherwise.
        template <typename T> [[nodiscard]] const T* get() const noexcept {
            const std::type_info* held = type->getType();
            return held != nullptr && *held == typeid(T) ? static_cast<const T*>(value) : nullptr;
        }

        void consume() noexcept {
            consumed = true;
        }
        [[nodiscard]] bool isConsumed() const noexcept {
            return consumed;
        }

      private:
        friend class EventBus;

        Event(const TypeDescriptor& eventType, std::string_view eventChannel, const void* eventValue) noexcept : type(&eventType), channel(eventChannel), value(eventValue) {}

        const TypeDescriptor* type;
        std::string_view channel;
        const void* value;
        bool consumed = false;
    };

    using Handler = std::function<void(Event&)>;
    template <typename T> using Listener = std::function<void(const T& value, Event& event)>;

    struct Options {
        // Listens only to events published on this channel. An empty channel listens to every channel.
        std::string channel{};
        int priority = 0;
        bool once = false;

        // Unsubscribes once the lifetime of the owner ended.
        Lifetime owner{};

        // Skips the events for which the filter returns `false`. A once listener stays until an event passes.
        std::function<bool(const Event&)> filter{};
    };

    // The priorities of the listeners of the engine and its plugins that act on a fact before the app hears it, such as the audio that comes back when the app becomes active, or after the app heard it, such as the storage that saves what the listeners of the app changed. The app listens between them with its own priorities.
    static constexpr int kBeforeApp = 1 << 24;
    static constexpr int kAfterApp = -(1 << 24);

    // The listeners of one event type, with its event name, its emits since its first listener and the listeners whose owner ended.
    struct Topic {
        std::string name;
        std::size_t listeners = 0;
        std::uint64_t emissions = 0;
        std::size_t stale = 0;
    };

    EventBus(const TypeRegistry& registry, FrameQueue& frameQueue);
    ~EventBus();

    EventBus(const EventBus&) = delete;
    EventBus& operator=(const EventBus&) = delete;

    // Listens to the events of the registered type `T`. Throws `std::logic_error` for a type that is not registered.
    template <typename T> Connection on(Listener<T> listener) {
        return on<T>(std::move(listener), Options{});
    }
    template <typename T> Connection on(Listener<T> listener, Options options) {
        requireListener(static_cast<bool>(listener));
        // clang-format off
        return on(types.get<T>(), [listener = std::move(listener)](Event& event) {
            listener(*static_cast<const T*>(event.getValue()), event);
        }, std::move(options));
        // clang-format on
    }

    // Listens to the events of a registered type through its descriptor, such as a scripting layer does, which reads the value through `Event::getValue`.
    Connection on(const TypeDescriptor& type, Handler handler);
    Connection on(const TypeDescriptor& type, Handler handler, Options options);

    // Delivers the event right away and returns whether a listener consumed it.
    template <typename T> bool emit(const T& value, std::string_view channel = {}) {
        return emit(types.get<T>(), &value, channel);
    }

    // Delivers a value as an event of a registered type, which must be a value of the C++ type of the event when it has one.
    bool emit(const TypeDescriptor& type, const void* value, std::string_view channel = {});

    // Asks the listeners of an event a question and returns whether one of them consumed it, such as whether a part of the app takes the next press of the back button. A question changes nothing, so it never counts among the events that listeners heard.
    template <typename T> bool ask(const T& value) {
        return ask(types.get<T>(), &value);
    }
    bool ask(const TypeDescriptor& type, const void* value);

    // Queues the event from any thread with a copy of its value. It is delivered on the frame thread at the end of the frame.
    template <typename T>
        requires(!std::same_as<std::remove_cvref_t<T>, TypeDescriptor>)
    void post(T value, std::string channel = {}) {
        // clang-format off
        queue.post([weak = std::weak_ptr<State>(state), registry = &types, value = std::move(value), channel = std::move(channel)] {
            if (const std::shared_ptr<State> target = weak.lock()) {
                target->deliver(registry->get<T>(), &value, channel);
            }
        });
        // clang-format on
    }

    // Queues a value as an event of a registered type without a C++ type, such as the values of an event that a script posts.
    template <typename T> void post(const TypeDescriptor& type, T value, std::string channel = {}) {
        // clang-format off
        queue.post([weak = std::weak_ptr<State>(state), type = &type, value = std::move(value), channel = std::move(channel)] {
            if (const std::shared_ptr<State> target = weak.lock()) {
                target->deliver(*type, &value, channel);
            }
        });
        // clang-format on
    }

    void clear() noexcept;

    // Counts the events that reached a listener, so the engine tells whether anything happened between two frames.
    [[nodiscard]] std::uint64_t getHeardCount() const noexcept {
        return state->heard;
    }

    // Fills `topics` with every event type that has ever had a listener, in the storage it holds.
    void readTopics(std::vector<Topic>& topics) const;

  private:
    using Listeners = Signal<Event&>;

    // The listeners of each event type, by the id of its descriptor.
    struct State {
        std::vector<std::unique_ptr<Listeners>> listeners;
        std::uint64_t heard = 0;

        bool deliver(const TypeDescriptor& type, const void* value, std::string_view channel);
        [[nodiscard]] Listeners* find(const TypeDescriptor& type) const noexcept;
        static bool run(Listeners& found, const TypeDescriptor& type, const void* value, std::string_view channel);
    };

    static void requireListener(bool present);
    static void requireEvent(const TypeDescriptor& type);

    const TypeRegistry& types;
    FrameQueue& queue;
    std::shared_ptr<State> state;
};

} // namespace haylen::core
