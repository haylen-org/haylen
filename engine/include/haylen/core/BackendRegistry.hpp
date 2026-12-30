#pragma once

#include <algorithm>
#include <format>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedList.hpp"

namespace haylen::core {

// The backends of one part of the engine by name, such as those that simulate the 2D worlds of the app, each until its owner ends or its connection is disconnected, and the one that new objects take: the backend that `choose` or `select` names, or the first backend added while none is named. The frame thread adds and chooses, any thread reads, and a backend that a reader got stays alive while the reader holds it. The type of a backend answers its name with `getName`, and each part of the engine derives a registry with the words of its messages.
template <typename Backend> class BackendRegistry {
  public:
    BackendRegistry(const BackendRegistry&) = delete;
    BackendRegistry& operator=(const BackendRegistry&) = delete;

    // Adds a backend until its owner ends or the connection is disconnected, while what it made keeps it alive. A backend that new objects took stays named after it leaves, so they take no other backend in its place. Throws `std::invalid_argument` for no backend and when a backend of the same name is registered already.
    Connection add(std::shared_ptr<Backend> backend, Lifetime owner) {
        if (backend == nullptr) {
            throw std::invalid_argument(std::format("The registry of the {} backends needs a backend to add.", words.kind));
        }

        const std::string name(backend->getName());
        if (contains(name)) {
            throw std::invalid_argument(std::format("A {} backend named \"{}\" is registered already.", words.kind, name));
        }

        Connection connection = backends.add(std::move(backend), std::move(owner));
        const std::scoped_lock lock(mutex);
        if (chosen.empty()) {
            chosen = name;
        }

        return connection;
    }

    // Names the backend that new objects take once it is added, such as the one that `haylen.json` names before the plugin that adds it starts.
    void choose(std::string name) {
        const std::scoped_lock lock(mutex);
        chosen = std::move(name);
    }

    // Throws `std::invalid_argument` with the names of the registered backends when none has the name.
    void select(std::string_view name) {
        static_cast<void>(get(name));
        choose(std::string(name));
    }

    // Throws `std::invalid_argument` with the names of the registered backends when none has the name.
    [[nodiscard]] std::shared_ptr<Backend> get(std::string_view name) const {
        std::shared_ptr<Backend> found = find(name);
        if (found == nullptr) {
            throw std::invalid_argument(std::format("No {} backend is named \"{}\". The registered backends are {}.", words.kind, name, listNames()));
        }

        return found;
    }

    // Throws `std::invalid_argument` when no backend is registered or when the named one is not among them, with the names of the registered backends.
    [[nodiscard]] std::shared_ptr<Backend> getSelected() const {
        const std::string name = getChosen();
        std::shared_ptr<Backend> found = find(name);
        if (found != nullptr) {
            return found;
        }

        const std::string names = listNames();
        if (names.empty()) {
            throw std::invalid_argument(std::string(words.missing));
        }

        throw std::invalid_argument(std::format("The {} backend \"{}\" that {} take is not registered. The registered backends are {}.", words.kind, name, words.takers, names));
    }

    [[nodiscard]] bool contains(std::string_view name) const {
        return find(name) != nullptr;
    }

    // The names in alphabetical order.
    [[nodiscard]] std::vector<std::string> getNames() const {
        std::vector<std::string> names;
        backends.forEach([&names](const Backend& backend) { names.emplace_back(backend.getName()); });
        std::ranges::sort(names);
        return names;
    }

  protected:
    // The words of the messages, which are literals: the kind of the backends, such as "2D physics", what takes them, such as "new worlds", and the whole sentence that says what to do when none is registered.
    struct Words {
        std::string_view kind;
        std::string_view takers;
        std::string_view missing;
    };

    explicit BackendRegistry(const Words& value) : words(value) {}
    ~BackendRegistry() = default;

  private:
    [[nodiscard]] std::shared_ptr<Backend> find(std::string_view name) const {
        return backends.findLast([name](const Backend& backend) { return backend.getName() == name; });
    }

    [[nodiscard]] std::string getChosen() const {
        const std::scoped_lock lock(mutex);
        return chosen;
    }

    // The names of the registered backends in quotes, joined by commas.
    [[nodiscard]] std::string listNames() const {
        std::string names;
        for (const std::string& name : getNames()) {
            names += names.empty() ? std::format("\"{}\"", name) : std::format(", \"{}\"", name);
        }

        return names;
    }

    Words words;
    OwnedList<Backend> backends;
    mutable std::mutex mutex;
    std::string chosen;
};

} // namespace haylen::core
