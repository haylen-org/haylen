#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/NamedStack.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

// The themes that start from another one and keep only what they change, which build again on top of it once another theme answers its name, such as after its file changed. A theme of the name of its own base starts from the one that it covers.
class DerivedThemes final {
  public:
    using Shared = std::shared_ptr<const Theme>;
    using Stack = core::NamedStack<Shared>;
    using Builder = std::function<Shared(const core::JsonReader& definition, const Theme& base)>;

    // Throws when the base that a theme of the name takes starts from a theme of that name itself.
    void requireNoCircle(const Stack& stack, std::string_view name, std::string_view base) const;

    // Follows the base of a theme that the stack holds until its connection ends.
    void add(Shared theme, Shared from, const core::JsonReader& definition, std::string base, core::Connection connection);

    // Builds every theme whose base another theme took the place of, once each and after the themes it starts from, and puts it in the place of the one before it. A theme whose base left or that no longer builds on it keeps its look, which the log tells.
    void follow(Stack& stack, const Builder& build);

  private:
    enum class Visit : std::uint8_t {
        Waiting,
        Open,
        Done,
    };

    struct Derived {
        Shared theme;
        Shared from;
        core::Json definition;
        core::JsonReader reader;
        std::string base;
        core::Connection connection;
        Visit visit = Visit::Waiting;
    };

    [[nodiscard]] Derived* find(const Shared& theme) const noexcept;
    [[nodiscard]] static Shared findBase(const Stack& stack, const Derived& derived);
    void rebuild(Stack& stack, const Builder& build, Derived& derived);

    // Tells once that a theme keeps its look without a base. A theme that took the place of the one it covered needs none.
    static void tellBaseLeft(const Derived& derived, bool circle);

    // Each one holds still, since its reader reads the definition beside it.
    std::vector<std::unique_ptr<Derived>> themes;
};

} // namespace haylen::ui
