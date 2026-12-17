#pragma once

#include <memory>
#include <stdexcept>
#include <typeinfo>
#include <utility>

namespace haylen::graphics3d {

// The settings that a camera gives one effect of its post chain: a value of the options type of the effect, such as `Bloom3D::Options`, which the effect draws the views of that camera with in place of its own options. Any type that copies and compares with `==` fits, so an effect of a plugin declares its own type the way the built-in effects do. Empty settings leave the effect with its own options. Copies share the value, which nothing changes once it is made.
class PostSettings3D final {
  public:
    PostSettings3D() = default;

    template <typename T> [[nodiscard]] static PostSettings3D of(T options) {
        PostSettings3D settings;
        settings.value = std::make_shared<const Holder<T>>(std::move(options));
        return settings;
    }

    [[nodiscard]] bool empty() const noexcept {
        return value == nullptr;
    }

    // The type of the value, or `void` for empty settings.
    [[nodiscard]] const std::type_info& getType() const noexcept {
        return value == nullptr ? typeid(void) : value->getType();
    }

    template <typename T> [[nodiscard]] bool holds() const noexcept {
        return value != nullptr && value->getType() == typeid(T);
    }

    // Throws `std::invalid_argument` when the settings are empty or hold a value of another type.
    template <typename T> [[nodiscard]] const T& get() const {
        if (!holds<T>()) {
            throw std::invalid_argument(value == nullptr ? "The settings are empty." : "The settings hold the options of another effect.");
        }

        return static_cast<const Holder<T>&>(*value).options;
    }

    friend bool operator==(const PostSettings3D& left, const PostSettings3D& right) noexcept {
        if (left.value == nullptr || right.value == nullptr) {
            return left.value == right.value;
        }

        return left.value->equals(*right.value);
    }

  private:
    class Value {
      public:
        Value() = default;
        Value(const Value&) = delete;
        Value& operator=(const Value&) = delete;
        virtual ~Value() = default;

        [[nodiscard]] virtual const std::type_info& getType() const noexcept = 0;
        [[nodiscard]] virtual bool equals(const Value& other) const noexcept = 0;
    };

    template <typename T> class Holder final : public Value {
      public:
        explicit Holder(T held) : options(std::move(held)) {}

        [[nodiscard]] const std::type_info& getType() const noexcept override {
            return typeid(T);
        }

        [[nodiscard]] bool equals(const Value& other) const noexcept override {
            return other.getType() == typeid(T) && static_cast<const Holder&>(other).options == options;
        }

        T options;
    };

    std::shared_ptr<const Value> value;
};

} // namespace haylen::graphics3d
