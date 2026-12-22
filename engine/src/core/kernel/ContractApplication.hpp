#pragma once

#include <memory>
#include <string>
#include <utility>

#include "haylen/core/Application.hpp"
#include "haylen/core/ApplicationClient.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"

namespace haylen::core {

// The application of an app whose kind a language runtime added through `haylen.core.Applications`, which hands the object of the runtime the entry of the app and the kernel of its engine as the engine starts, and tells it when the engine stops. In development the runtime reloads the changed files of the folder of the entry and takes the messages of the debugger client while the app plays.
class ContractApplication final : public Application {
  public:
    ContractApplication(ApplicationClient value, std::string path) noexcept : runtime(value), entry(std::move(path)) {}
    ~ContractApplication() override;

    ContractApplication(const ContractApplication&) = delete;
    ContractApplication& operator=(const ContractApplication&) = delete;

    void start(Engine& engine) override;
    void stop(Engine& engine) override;

  private:
    // Hands the messages of the debugger client to the runtime.
    class Debugger final : public platform::DevelopmentSession::Extension {
      public:
        explicit Debugger(ApplicationClient value) noexcept : runtime(value) {}

        [[nodiscard]] bool isHalted() const noexcept override;
        void receive(Json message) override;
        void disconnect() override;

      private:
        ApplicationClient runtime;
    };

    // Hands the runtime the bytes of every changed file of the folder of the entry.
    class Sources final : public platform::HotReloadPlugin::Handler {
      public:
        explicit Sources(ApplicationClient value) noexcept : runtime(value) {}

        [[nodiscard]] Result reload(Engine& engine, const std::string& path) override;

      private:
        ApplicationClient runtime;
    };

    void detach() noexcept;

    ApplicationClient runtime;
    std::string entry;
    Debugger debugger{runtime};
    platform::DevelopmentSession* session = nullptr;
    Connection reloads;
};

} // namespace haylen::core
