#include "gpu/Desktop.hpp"

#include <windows.h>

namespace haylen::gpu {

// The window station of the process shows its desktops only when it is the interactive one of the session, which a service or a remote shell does not get.
bool Desktop::isMissing() noexcept {
    HWINSTA station = GetProcessWindowStation();
    USEROBJECTFLAGS flags{};
    if (station == nullptr || GetUserObjectInformationW(station, UOI_FLAGS, &flags, sizeof(flags), nullptr) == FALSE) {
        return false;
    }

    return (flags.dwFlags & WSF_VISIBLE) == 0;
}

} // namespace haylen::gpu
