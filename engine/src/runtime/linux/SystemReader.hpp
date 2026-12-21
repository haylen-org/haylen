#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::platform::linux {

// Reads what Linux tells about the device from the texts of its files and variables, such as the distribution in `/etc/os-release` and the processor in `/proc/cpuinfo`. It compiles on every platform, so the tests of every host check it with files of their own.
class SystemReader final {
  public:
    // The whole text of a file, which is empty when the file cannot be read.
    [[nodiscard]] static std::string readText(const std::filesystem::path& file);

    // The first line of a file without the spaces around it, as the attributes of `/sys` hold their values.
    [[nodiscard]] static std::string readValue(const std::filesystem::path& file);

    // The distribution that `PRETTY_NAME` names, or `VERSION_ID` without it, followed by the release of the kernel, such as `Ubuntu 24.04.1 LTS (Linux 6.8.0-45-generic)`.
    [[nodiscard]] static std::string readOsVersion(std::string_view osRelease, std::string_view kernel);

    // The `model name` of the first processor, which ARM processors often leave out.
    [[nodiscard]] static std::string readCpuName(std::string_view cpuInfo);

    // The value of a variable of the environment of the process, which is empty when it is not set.
    [[nodiscard]] static std::string readVariable(const char* name);

  private:
    [[nodiscard]] static std::vector<std::string_view> splitLines(std::string_view text);
    [[nodiscard]] static std::string_view trim(std::string_view text);
    [[nodiscard]] static std::string unquote(std::string_view value);
};

} // namespace haylen::platform::linux
