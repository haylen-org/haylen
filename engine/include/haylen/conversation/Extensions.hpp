#pragma once

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::conversation {

// The functions that the expressions of conversations call and the kinds of steps that conversations name, which plugins and the app add under owners. A name taken by an entry stays taken until the entry leaves.
class Extensions final {
  public:
    static constexpr std::string_view kService = "haylen.conversation.Extensions";

    // Answers a call of a function with the values of its arguments in order.
    using Function = std::function<core::Json(std::span<const core::Json> arguments)>;

    // Runs a step of a kind with the value of its key and the variables of the walk, and answers a map of the variables that the step sets, or null for none.
    using StepType = std::function<core::Json(const core::Json& arguments, const core::Json& variables)>;

    // Adds a function under a name of letters, digits, `_` and `.` that starts with a letter, until the owner ends or the connection is disconnected. Throws `std::invalid_argument` for another name, a name that another function takes and an empty function.
    core::Connection addFunction(std::string_view name, Function function, core::Lifetime owner);

    // Adds a kind of step under a key of the id of its plugin, a dot and a word, such as `camera.shot` or `camera-rig.shot`, until the owner ends or the connection is disconnected. Throws `std::invalid_argument` for a key without a dot inside it, a key that another kind takes and an empty kind.
    core::Connection addStepType(std::string_view key, StepType type, core::Lifetime owner);

    // Finds the extension of a name, or null for one that nothing adds. What it returns lives as long as the caller holds it, so an extension may leave from inside its own call.
    [[nodiscard]] std::shared_ptr<const Function> findFunction(std::string_view name) const;
    [[nodiscard]] std::shared_ptr<const StepType> findStepType(std::string_view key) const;

  private:
    template <typename T> struct Entry final : core::Connection::Link {
        std::string name;
        T extension;
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    template <typename T> static core::Connection add(std::vector<std::shared_ptr<Entry<T>>>& entries, std::string_view name, T value, core::Lifetime owner, std::string_view kind);
    template <typename T> [[nodiscard]] static std::shared_ptr<const T> find(const std::vector<std::shared_ptr<Entry<T>>>& entries, std::string_view name);

    // Whether a name starts with a letter and holds letters, digits, `_`, `.` and the given sign, without a dot at its end.
    [[nodiscard]] static bool isName(std::string_view name, char sign) noexcept;

    std::vector<std::shared_ptr<Entry<Function>>> functions;
    std::vector<std::shared_ptr<Entry<StepType>>> stepTypes;
};

} // namespace haylen::conversation
