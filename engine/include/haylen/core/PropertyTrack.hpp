#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TweenTrack.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// A tween track that animates one native value through a getter and a setter, such as the position of a sprite or the zoom of a camera, without running any script.
class PropertyTrack final : public TweenTrack {
  public:
    using Getter = std::function<Variant()>;
    // Returns whether the value reached the target, which answers `false` once the target no longer takes values, such as a handle that was released.
    using Setter = std::function<bool(const Variant&)>;

    // The getter and the setter of one value.
    struct Access {
        Getter read;
        Setter write;
    };

    // The lifetime of the target identifies it for overwriting and cancelling by target and cancels the tween once it ended, so the tween never writes into an object that is gone. The field names name the value, and a value spread over two fields, such as `x` and `y`, names both. Throws `std::invalid_argument` without a getter, a setter or a target lifetime with an owner.
    PropertyTrack(Lifetime owner, std::vector<std::string> names, Getter read, Setter write, TweenProperty value);

    // Animates the property of an object of a registered type by its name, a property of the type or of a base that the type marks with `animate`. The track stops writing once the lifetime ends or the type tells that the object is no longer usable. Throws `std::invalid_argument` for a property that the type does not have or does not mark with `animate`.
    [[nodiscard]] static std::unique_ptr<PropertyTrack> forProperty(const TypeDescriptor& type, void* object, std::string_view name, Lifetime owner, TweenProperty value);

    // Returns the getter and the setter of the property of an object of a registered type that `forProperty` animates, whose setter answers `false` once the type tells that the object is no longer usable. Throws `std::invalid_argument` as `forProperty` does.
    [[nodiscard]] static Access accessProperty(const TypeDescriptor& type, void* object, std::string_view name);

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
