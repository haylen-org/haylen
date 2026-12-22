#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

class Application;

// The kinds of apps that the language runtimes of the process run, which the kernel keeps, such as an app of C# or of a small language of a plugin. The `kind` of `haylen.json` names the kind of an app, and the player makes the application of an app of an added kind here, while the kinds `lua` and `cpp` are the applications that the program of the process makes itself through `Application::create`.
class Applications final {
  public:
    // Makes the application of one app of the kind.
    using Factory = std::function<std::unique_ptr<Application>()>;

    // The kinds whose applications the program of the process makes itself.
    static constexpr std::string_view kLua = "lua";
    static constexpr std::string_view kCpp = "cpp";

    // Adds a kind until the connection is disconnected or its owner ends. Throws `std::invalid_argument` for a missing factory, for a kind that is no name of lowercase letters and digits that starts with a letter, for `lua` and `cpp`, and for a kind that is added already.
    [[nodiscard]] Connection add(std::string kind, Factory factory, Lifetime owner);

    // Whether a language runtime added the kind.
    [[nodiscard]] bool has(std::string_view kind);

    // Makes the application of an app of the kind. Throws `std::runtime_error` with a sentence that names the kind when no language runtime added it.
    [[nodiscard]] std::unique_ptr<Application> create(std::string_view kind);

    // Whether a text is a name that a kind takes: lowercase letters and digits that start with a letter.
    [[nodiscard]] static bool isName(std::string_view kind) noexcept;

  private:
    struct Added final : Connection::Link {
        Lifetime owner;
        bool connected = true;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }
    };

    struct Entry {
        std::string kind;
        Factory factory;
        std::shared_ptr<Added> added;
    };

    const Entry* find(std::string_view kind);

    std::vector<Entry> entries;
};

} // namespace haylen::core
