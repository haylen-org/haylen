#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::core {

class Kernel;
class PluginScope;

// The plugins that one scope starts, the process or an engine, in the order they were added: the built-ins of the engine, the plugins of the platform and the plugins of the app. The app removes plugins, chooses the provider of a service and adds plugins before any of them starts, and the whole set is checked before the first one starts.
class PluginSet final {
  public:
    // A plugin set that cannot start, with the problem that tests check and a sentence that names both sides of it.
    class Error final : public std::runtime_error {
      public:
        enum class Problem : std::uint8_t {
            Entry,
            Version,
            Duplicate,
            Unknown,
            Choice,
            TwoProviders,
            Missing,
            EngineService,
            Cycle,
            Scope,
            Stage,
        };

        Error(Problem value, const std::string& message) : std::runtime_error(message), problem(value) {}

        [[nodiscard]] Problem getProblem() const noexcept {
            return problem;
        }

      private:
        Problem problem;
    };

    explicit PluginSet(Kernel& kernel);
    ~PluginSet();
    PluginSet(PluginSet&& other) noexcept;
    PluginSet& operator=(PluginSet&& other) noexcept;
    PluginSet(const PluginSet&) = delete;
    PluginSet& operator=(const PluginSet&) = delete;

    void add(std::unique_ptr<Plugin> plugin);

    // Adds a plugin of the contract through its entry, which fills its definition at once, so a plugin built for another version of the contract or with an id that the set holds already fails here.
    void add(std::string_view id, HaylenPluginEntry entry);

    void remove(std::string_view id);

    // Picks the plugin whose provider of a service the set uses when several plugins provide it.
    void choose(std::string_view service, std::string_view id);

    [[nodiscard]] bool contains(std::string_view id) const noexcept;

    // The sections of `haylen.json` that the plugins of the set and of the process read.
    [[nodiscard]] std::vector<std::string_view> getConfigSections() const;

    // Checks the whole set for the scope that starts it, with the services that run already in the kernel, and throws `Error` with the first problem.
    void check(PluginDefinition::Scope scope) const;

    [[nodiscard]] Kernel& getKernel() const noexcept {
        return *kernel;
    }

  private:
    friend class PluginScope;

    struct Entry {
        std::string id;
        std::unique_ptr<Plugin> face;
        std::unique_ptr<PluginDefinition> built;
        HaylenPluginDefinition definition{};
    };

    // A provision that wraps a service, with the plugins it stands before and after.
    struct Wrapper {
        Entry* entry = nullptr;
        HaylenNames before{};
        HaylenNames after{};
    };

    void adopt(std::unique_ptr<Entry> entry);
    [[nodiscard]] Entry* find(std::string_view id) const noexcept;
    [[nodiscard]] std::vector<Entry*> findProviders(std::string_view service) const;

    // The plugin of the set whose provider of a service the set uses, or null when the set holds none and the kernel may provide it.
    [[nodiscard]] Entry* resolve(std::string_view service) const;

    // The plugins in the order they start, each one after the plugins of the set that provide what it requires and otherwise in the order of the set.
    [[nodiscard]] std::vector<Entry*> sortByRequirements() const;

    // The wrappers of a service from the innermost, which stack in the order of the set, the latest outermost, unless their `before` and `after` say otherwise.
    [[nodiscard]] std::vector<Entry*> sortWrappers(std::string_view service) const;

    void checkChoices() const;
    void checkProviders() const;
    void checkRequirements() const;
    void checkScope(PluginDefinition::Scope scope) const;
    void checkHooks(PluginDefinition::Scope scope) const;
    void checkWrappers() const;
    [[nodiscard]] static std::string_view getText(HaylenString text) noexcept;
    [[nodiscard]] static bool isProcess(const Entry& entry) noexcept;
    [[nodiscard]] static bool names(HaylenNames list, std::string_view id) noexcept;
    [[nodiscard]] static std::string quote(const std::vector<Entry*>& plugins);

    Kernel* kernel;
    std::vector<std::unique_ptr<Entry>> entries;
    std::vector<std::pair<std::string, std::string>> choices;
};

} // namespace haylen::core
