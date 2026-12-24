#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/SceneLoad.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::nodes {
class World;
}

namespace haylen::core {

class Engine;
template <typename T> class TypeBuilder;

// A screen of the app, such as a menu or a level. Every scene goes through the same states: it loads, enters the stack, is covered while other scenes sit on top of it, exits and unloads, and a scene that unloaded can load again. Only the top scene updates and hears the input of the player, when it is not covered and its process mode lets it run in the current pause state, and scenes below a transparent scene keep rendering. A scene hears that input through `input::Input::listen` with its lifetime as the owner, and its listener checks `SceneManager::isTakingInput`. Connections a scene listens with, and any connection added to its scope, end when it unloads. Every scene owns a `nodes::World` from the start of its load until it unloads, with its trees of nodes and the parts of its world, such as its physics worlds and its render world, which pauses while the scene is covered and is destroyed once the scene unloaded.
class Scene {
  public:
    enum class State : std::uint8_t {
        Created,
        Loading,
        Loaded,
        Entering,
        Active,
        Covered,
        Exiting,
        Exited,
        Unloaded,
    };

    virtual ~Scene() = default;

    static void describe(TypeBuilder<Scene>& type);

    // The name the debug overlay shows the scene by, `Scene` unless the scene gives one.
    [[nodiscard]] virtual std::string getName() const;

    // Loads what the scene needs before it enters, while the transition covers the screen or before an effect that shows both scenes starts. The load finishes when the hook returns, or later through the deferrals and preloads of the load. An exception fails the load.
    virtual void load(Engine& engine, SceneLoad& context);

    // Enters the stack with the `parameters` of the change, or null for a change without them.
    virtual void enter(Engine& engine, const Variant& parameters);

    // The top scene after a change hears when its transition finished and input reaches it again.
    virtual void enterTransitionFinished(Engine& engine);

    // The top scene before a change hears when the transition starts to take it off the screen.
    virtual void exitTransitionStarted(Engine& engine);
    virtual void exit(Engine& engine);

    // Releases what the scene loaded. Every scene that started loading unloads once, after its exit, when its load failed or when a preload is cancelled, so it must also release a partial load.
    virtual void unload(Engine& engine);

    // Another scene was pushed on top of the scene, or the scenes above it were popped.
    virtual void pause(Engine& engine);
    virtual void resume(Engine& engine);

    // The game pause stops or starts the scene by its process mode. A scene is paused when the change stops it and unpaused when the change lets it run again, so a scene that runs only while the game is paused is unpaused when the game pauses.
    virtual void paused(Engine& engine);
    virtual void unpaused(Engine& engine);

    virtual void fixedUpdate(Engine& engine, float stepSeconds);
    virtual void update(Engine& engine, float deltaSeconds);

    // Runs after every scene and plugin updated, before anything draws, such as a camera that follows what moved in the update.
    virtual void lateUpdate(Engine& engine, float deltaSeconds);
    virtual void render(Engine& engine);

    // Draws the interface of the scene, over what every scene of its view drew in `render`.
    virtual void ui(Engine& engine);

    [[nodiscard]] virtual bool isTransparent() const;

    // The mode `Inherit`, the default, takes the mode of the scene below and resolves to `Pausable` at the bottom of the stack.
    [[nodiscard]] virtual ProcessMode getProcessMode() const;

    [[nodiscard]] State getState() const noexcept {
        return state;
    }

    // Returns the progress of the running load, 1 once the scene loaded and 0 before it starts loading or after it unloaded.
    [[nodiscard]] SceneLoad::Progress getLoadProgress() const;

    // Connects the slot until the scene unloads.
    template <typename... Args> Connection listen(Signal<Args...>& signal, typename Signal<Args...>::Slot slot) {
        Connection connection = signal.connect(std::move(slot));
        connections.add(connection);
        return connection;
    }

    [[nodiscard]] ConnectionScope& getConnections() noexcept {
        return connections;
    }

    // The world of the scene, which it owns from the start of its load until it unloads. Throws `std::logic_error` outside that time and in an app that leaves out the plugin of the nodes.
    [[nodiscard]] const std::shared_ptr<nodes::World>& getWorld() const;

    // Whether the scene owns a world now.
    [[nodiscard]] bool hasWorld() const noexcept {
        return world != nullptr;
    }

    // The lifetime that ends when the scene unloads, which owns the listeners, timers, tweens and jobs that the scene registers with it. A scene that loads again gives a new one.
    [[nodiscard]] Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

  private:
    friend class SceneManager;

    State state = State::Created;
    std::shared_ptr<SceneLoad> loading;
    std::shared_ptr<nodes::World> world;
    ConnectionScope connections;
    LifetimeSource lifetime;
};

template <> struct EnumNames<haylen::core::Scene::State> : EnumTable<haylen::core::Scene::State> {
    static constexpr std::array<Entry, 9> kNames{{{"created", Value::Created}, {"loading", Value::Loading}, {"loaded", Value::Loaded}, {"entering", Value::Entering}, {"active", Value::Active}, {"covered", Value::Covered}, {"exiting", Value::Exiting}, {"exited", Value::Exited}, {"unloaded", Value::Unloaded}}};
};

} // namespace haylen::core
