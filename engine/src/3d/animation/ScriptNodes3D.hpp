#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/ScriptNode3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::animation3d {

// The script nodes of the animators of an engine, which the 3D animation plugin weighs in the stage `haylen.stage.preUpdate`, before the nodes plugin moves the animators, since the function of a node may run Lua and a pool of components runs none.
class ScriptNodes3D final {
  public:
    // Adds a script node of the animator under a name, which its errors name, and returns the connection that removes it, which also ends with its owner. Throws `std::invalid_argument` for an empty name, no input, an input that repeats, an input that names no layer of the animator or an additive one, and no function.
    core::Connection add(const Animator3D& animator, std::string name, ScriptNode3D node, core::Lifetime owner);

    // Runs the function of every connected node over a copy of the list, so a function may add and remove nodes, and blends the layers of its animator by the shares of the weights it wrote. Throws `std::invalid_argument` with the name of the node for a weight that is not a finite number of 0 or more, for weights that are all 0 and for an input whose layer left the animator.
    void weigh(float deltaSeconds);

    void clear() noexcept;

  private:
    // A node with the weights it wrote last, which a disconnect while its function runs ends once the function returns.
    struct Entry final : core::Connection::Link {
        Animator3D animator;
        std::string name;
        ScriptNode3D node;
        std::vector<float> weights;
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;
        bool running = false;

        Entry(const Animator3D& target, std::string label, ScriptNode3D value, core::Lifetime lifetime);

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override;
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override;
    };

    static void weigh(Entry& entry, float deltaSeconds);
    static void apply(Entry& entry);

    std::vector<std::shared_ptr<Entry>> entries;
    std::vector<std::shared_ptr<Entry>> running;
};

} // namespace haylen::animation3d
