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

namespace haylen::io {
class Package;
}

namespace haylen::core {

class Kernel;
class PluginScope;

// The plugins that one scope starts, the process or an engine, in the order they were added: the built-ins of the engine, the plugins of the platform and the plugins of the app. The app removes plugins, chooses the provider of a service and adds plugins before any of them starts, and the whole set is checked before the first one starts. A plugin id is words of lowercase letters, digits and dashes that start with a letter, joined by dots, and only the plugins of the engine, which join through `addBuiltIn`, take the prefix `haylen.`, so a plugin that replaces a built-in provides or wraps its services under an id of its own.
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
            Id,
            Reserved,
            ProcessService,
        };

        Error(Problem value, const std::string& message) : std::runtime_error(message), problem(value) {}

        [[nodiscard]] Problem getProblem() const noexcept {
            return problem;
        }

      private:
        Problem problem;
    };

    // The prefix of the ids of the plugins of the engine.
    static constexpr std::string_view kReservedPrefix = "haylen.";

    explicit PluginSet(Kernel& kernel);
    ~PluginSet();
    PluginSet(PluginSet&& other) noexcept;
    PluginSet& operator=(PluginSet&& other) noexcept;
    PluginSet(const PluginSet&) = delete;
    PluginSet& operator=(const PluginSet&) = delete;

    // Adds a plugin of C++, whose id cannot take the prefix `haylen.` of the plugins of the engine.
    void add(std::unique_ptr<Plugin> plugin);

    // Adds a plugin of the engine, whose id is `haylen.` and its context, such as `haylen.audio`, with the name of a second plugin of the context after it, such as `haylen.platform.return-hold`. Only the engine adds its built-ins and the plugins of its Lua layer this way.
    void addBuiltIn(std::unique_ptr<Plugin> plugin);

    // Adds a plugin of the contract through its entry, which fills its definition at once and which the set releases once it lets the plugin go, so a plugin built for another version of the contract or with an id that the set holds already fails here.
    void add(std::string_view id, HaylenPluginEntry entry);

    void remove(std::string_view id);

    // Picks the plugin whose provider of a service the set uses when several plugins provide it.
    void choose(std::string_view service, std::string_view id);

    [[nodiscard]] bool contains(std::string_view id) const noexcept;

    // Keeps a service of the process from the plugins of the set, such as the window from an app that another app runs inside it, whose engine then withholds it too. Only a plugin of the set still provides it.
    void withhold(std::string_view service);
    [[nodiscard]] const std::vector<std::string>& getWithheld() const noexcept {
        return withheld;
    }

    // Whether the process hands the service to the scope of the set.
    [[nodiscard]] bool reaches(std::string_view service) const;

    // The sections of `haylen.json` that the plugins of the set and of the process read.
    [[nodiscard]] std::vector<std::string_view> getConfigSections() const;

    // Checks the whole set for the scope that starts it, with the services that run already in the kernel, and throws `Error` with the first problem.
    void check(PluginDefinition::Scope scope) const;

    [[nodiscard]] Kernel& getKernel() const noexcept {
        return *kernel;
    }

    // The package of the app whose engine the set starts, which an application reads in `Application::configurePlugins` for the plugins that the package carries, such as the plugin files that the Lua layer runs, or null for the set of an app that did not load.
    [[nodiscard]] const io::Package* findPackage() const noexcept {
        return package.get();
    }
    void setPackage(std::shared_ptr<const io::Package> value) noexcept {
        package = std::move(value);
    }

  private:
    friend class PluginScope;

    // A plugin with its definition, which it holds once the set accepted the version of the plugin and releases when it goes.
    struct Entry {
        Entry() = default;
        ~Entry();
        Entry(const Entry&) = delete;
        Entry& operator=(const Entry&) = delete;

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

    [[nodiscard]] static std::unique_ptr<Entry> describe(std::unique_ptr<Plugin> plugin);
    void adopt(std::unique_ptr<Entry> entry, bool builtIn);
    [[nodiscard]] static bool isValidId(std::string_view id) noexcept;
    [[nodiscard]] Entry* find(std::string_view id) const noexcept;
    [[nodiscard]] std::vector<Entry*> findProviders(std::string_view service) const;

    // The plugin of the set whose provider of a service the set uses, or null when the set holds none and the kernel may provide it.
    [[nodiscard]] Entry* resolve(std::string_view service) const;

    // The scope of the process, whose plugins run a part in the engine of this set, or null for the set of the process and for the set of an embedded app, which runs none of those parts.
    [[nodiscard]] const PluginScope* findProcess(PluginDefinition::Scope scope) const;

    // The plugins in the order they start, each one after the plugins that provide what it requires and otherwise in the order of the set, with the plugins of the process, whose parts of the engine start with the set, before its own.
    [[nodiscard]] std::vector<Entry*> sortByRequirements(const PluginScope* process) const;
    void placeAfterProviders(Entry* entry, const PluginScope* process, std::vector<Entry*>& waiting, std::vector<Entry*>& sorted) const;

    // The plugin that starts before another one for a service that the other requires, or null when no plugin has to.
    [[nodiscard]] Entry* findProvider(const Entry& entry, const HaylenServiceRequirement& requirement, const PluginScope* process) const;

    // The wrappers of a service from the innermost, which stack in the order of the set, the latest outermost, unless their `before` and `after` say otherwise.
    [[nodiscard]] std::vector<Entry*> sortWrappers(std::string_view service) const;

    void checkChoices() const;
    void checkProviders() const;
    void checkRequirements(PluginDefinition::Scope scope) const;
    void checkProvided(const Entry& entry, const HaylenServiceRequirement& requirement) const;
    void releasePlugins() noexcept;
    void checkScope(PluginDefinition::Scope scope) const;
    void checkHooks(PluginDefinition::Scope scope) const;
    void checkWrappers() const;
    void checkProcessServices() const;
    [[nodiscard]] static std::string_view getText(HaylenString text) noexcept;
    [[nodiscard]] static bool isProcess(const Entry& entry) noexcept;
    [[nodiscard]] static bool isOfEngine(const HaylenServiceRequirement& requirement) noexcept;
    [[nodiscard]] static bool names(HaylenNames list, std::string_view id) noexcept;
    [[nodiscard]] static std::string quote(const std::vector<Entry*>& plugins);

    Kernel* kernel;
    std::shared_ptr<const io::Package> package;
    std::vector<std::unique_ptr<Entry>> entries;
    std::vector<std::pair<std::string, std::string>> choices;

    std::vector<std::string> withheld;

    // The services of the plugins that left the set, each with the plugin that provided it, so a plugin that requires one names the plugin that the app removed.
    std::vector<std::pair<std::string, std::string>> removedProvisions;
};

} // namespace haylen::core
