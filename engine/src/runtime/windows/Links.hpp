#pragma once

#include <windows.h>

#include <cstddef>
#include <string>
#include <string_view>

#include "haylen/platform/LinksProvider.hpp"

namespace haylen::platform::windows {

// Hands the links that Windows opens to the instance of the app that runs. Windows starts a new process for every link of a URL scheme that the registry names, with the link after `--link`, so the new process writes the link into the named pipe of the app in the session of the person, and the instance that runs reads it there on a thread of its own and reports it to the system state of the process.
class Links final : public LinksProvider {
  public:
    [[nodiscard]] bool forward(std::string_view identifier, std::string_view url) noexcept override;
    void listen(std::string_view identifier) override;

  private:
    static constexpr DWORD kMaxLinkBytes = 64 * 1024;
    static constexpr DWORD kBusyMilliseconds = 2000;

    // The pipe of the app in the session of the person, so the apps of other sessions never take its links.
    [[nodiscard]] static std::wstring getPipeName(std::string_view identifier);
    static void serve(const std::wstring& name);
};

} // namespace haylen::platform::windows
