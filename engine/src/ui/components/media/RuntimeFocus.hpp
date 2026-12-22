#pragma once

#include <memory>

namespace haylen::platform {
class EmbeddedRuntime;
}

namespace haylen::ui {

// The input of the player that a `runtimeView` node gives the embedded app it shows. The node that takes the place of the node in a GUI that builds again keeps it, so the app keeps the keys and fingers that are down, and the app loses the input once no node holds it any more.
class RuntimeFocus final {
  public:
    explicit RuntimeFocus(const std::shared_ptr<platform::EmbeddedRuntime>& target);
    ~RuntimeFocus();

    RuntimeFocus(const RuntimeFocus&) = delete;
    RuntimeFocus& operator=(const RuntimeFocus&) = delete;

    // Whether it gives the input to that app.
    [[nodiscard]] bool isFor(const platform::EmbeddedRuntime& target) const noexcept;

  private:
    std::weak_ptr<platform::EmbeddedRuntime> runtime;
};

} // namespace haylen::ui
