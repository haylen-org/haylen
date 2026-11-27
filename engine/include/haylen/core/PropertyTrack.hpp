#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TweenTrack.hpp"
#include "haylen/core/TweenValue.hpp"

namespace haylen::core {

// A tween track that animates one native value through a getter and a setter, such as the position of a sprite or the zoom of a camera, without running any script.
class PropertyTrack final : public TweenTrack {
  public:
    using Getter = std::function<TweenValue()>;
    // Returns whether the value reached the target, which answers `false` once the target no longer takes values, such as a handle that was released.
    using Setter = std::function<bool(const TweenValue&)>;

    // The lifetime of the target identifies it for overwriting and killing by target and kills the tween once it ended, so the tween never writes into an object that is gone. The field names name the value, and a value spread over two fields, such as `x` and `y`, names both. Throws `std::invalid_argument` without a getter, a setter or a target lifetime with an owner.
    PropertyTrack(Lifetime owner, std::vector<std::string> names, Getter read, Setter write, TweenProperty value);

    void begin() override;
    void render(float progress, int loops) override;
    [[nodiscard]] bool isAlive() const override;
    [[nodiscard]] float getDistance() const override;
    [[nodiscard]] const Lifetime& getTarget() const noexcept override {
        return target;
    }
    [[nodiscard]] std::vector<std::string> getFields() const override;
    bool release(std::string_view name) override;

  private:
    Lifetime target;
    std::vector<std::string> fields;
    Getter getter;
    Setter setter;
    TweenProperty property;
    bool reachable = true;
    bool released = false;
};

} // namespace haylen::core
