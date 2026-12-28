// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a7a23ccfe2246ba06a6aa1531c8ca5ee7343928f672597daad12fb74e5af0e8e`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.MainThread`, which calls the table of its provider. Runs work on the main thread of the system, the thread of the windows and views of the platform, where the system wants the calls to its user interface, such as to open a child dialog, a tray icon or a menu of the Dock. The works run after the call that asked for them returns, in the order that they were asked for.
class MainThreadClient final {
  public:
    // What the work receives on the main thread.
    struct Run {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_MAIN_THREAD_RUN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.MainThread.Run";

        bool frameThread{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformMainThreadRun toC(const Run& value) noexcept {
            HaylenPlatformMainThreadRun result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.frameThread = value.frameThread;
            return result;
        }
        [[nodiscard]] static Run fromC(const HaylenPlatformMainThreadRun& value) noexcept {
            Run result;
            result.frameThread = value.frameThread;
            result.next = value.header.next;
            return result;
        }
    };

    // How the work runs.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_MAIN_THREAD_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.MainThread.Options";

        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformMainThreadOptions toC(const Options& value) noexcept {
            HaylenPlatformMainThreadOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPlatformMainThreadOptions& value) noexcept {
            Options result;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.MainThread";
    static constexpr std::string_view kAbsent = "This platform has no main thread that native code reaches, as in the worker of a web page, whose page runs the web modules of the plugins instead.";

    MainThreadClient() = default;
    explicit MainThreadClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformMainThreadTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void run(HaylenCallback work, const MainThreadClient::Options& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(work);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformMainThreadOptions optionsValue = MainThreadClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->run(self, work, &optionsValue, failure.getError());
        failure.check(code, kName, "run");
    }

  private:
    const HaylenPlatformMainThreadTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
