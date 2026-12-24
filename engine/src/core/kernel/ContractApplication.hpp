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

// The application of an app whose kind a language runtime added through `haylen.core.Applications`, which hands the object of the runtime the entry of the app, the code of its compiler where the package holds it or else the source, and the kernel of its engine as the engine starts, and tells it when the engine stops. In development the runtime reloads the changed files of the folder of the entry and takes the messages of the debugger client while the app plays.
class ContractApplication final : public Application {
  public:
    // The entry is the path of the source that starts an app, and the code the suffix of what the compiler of the runtime writes in its place, or empty.
    ContractApplication(ApplicationClient value, std::string path, std::string compiled) noexcept : runtime(value), entry(std::move(path)), code(std::move(compiled)) {}
    ~ContractApplication() override;

    ContractApplication(const ContractApplication&) = delete;
    ContractApplication& operator=(const ContractApplication&) = delete;

    void start(Engine& engine) override;
    void stop(Engine& engine) override;

  private:
    // Hands the messages of the debugger client to the runtime, and answers the requests that the runtime refuses.
    class Debugger final : public platform::DevelopmentSession::Extension {
      public:
        explicit Debugger(ApplicationClient value) noexcept : runtime(value) {}

        [[nodiscard]] bool isHalted() const noexcept override;
        void receive(Json message) override;
        void disconnect() override;

        void attach(platform::DevelopmentSession* value) noexcept {
            session = value;
        }

      private:
        ApplicationClient runtime;
        platform::DevelopmentSession* session = nullptr;
        int sequence = 0;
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
    [[nodiscard]] std::string getCompiledEntry() const;

    ApplicationClient runtime;
    std::string entry;
    std::string code;
    Debugger debugger{runtime};
    platform::DevelopmentSession* session = nullptr;
    Connection reloads;
};

} // namespace haylen::core
