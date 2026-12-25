#include "runtime/headless/DataFolder.hpp"

#include <cerrno>
#include <format>
#include <stdexcept>
#include <string>
#include <system_error>

#include <sys/stat.h>
#include <unistd.h>

namespace haylen::platform::headless {

// The temporary directory of Linux is one for the whole machine, so the name carries the user, and a folder or a link that somebody else prepared under that name is refused instead of written into.
std::filesystem::path DataFolder::open() {
    const uid_t user = ::getuid();
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / std::format("haylen-headless-{}", user);
    if (::mkdir(folder.c_str(), S_IRWXU) == 0) {
        return folder;
    }

    const int reason = errno;
    if (reason != EEXIST) {
        throw std::runtime_error(std::format("The headless player could not make the folder \"{}\" for the data of its apps, with the reason \"{}\". Name another temporary folder with the variable \"TMPDIR\".", folder.string(), std::generic_category().message(reason)));
    }

    struct stat status{};
    const bool own = ::lstat(folder.c_str(), &status) == 0 && S_ISDIR(status.st_mode) && status.st_uid == user;
    if (!own || ::chmod(folder.c_str(), S_IRWXU) != 0) {
        throw std::runtime_error(std::format("The headless player keeps the data of its apps in \"{}\", which is no folder of yours. Remove it, or name another temporary folder with the variable \"TMPDIR\".", folder.string()));
    }

    return folder;
}

} // namespace haylen::platform::headless
