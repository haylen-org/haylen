#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace haylen::platform {

// The `file` URLs that carry the files that open the app over the same paths as its links, as the systems hand them: a file of a type that the app declares reaches the engine as such a URL, which the engine publishes as `fileOpened` instead of `linkOpened`.
class FileUrl final {
  public:
    // The URL of an absolute path, with every byte that a path of a URL does not keep as it is written as a percent escape, such as `file:///C:/Levels/My%20Level.level` for `C:\Levels\My Level.level` on Windows.
    [[nodiscard]] static std::string fromPath(const std::filesystem::path& path);

    // The path of a `file` URL of this machine or of a share of the network, with the forward slashes of a generic path, or nothing for any other URL.
    [[nodiscard]] static std::optional<std::string> toPath(std::string_view url);

  private:
    static constexpr std::string_view kScheme = "file://";
    static constexpr std::array<char, 16> kHex{'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

    [[nodiscard]] static bool isKept(unsigned char character) noexcept;
    [[nodiscard]] static std::optional<std::string> decode(std::string_view text);
    [[nodiscard]] static int readHex(char character) noexcept;
};

} // namespace haylen::platform
