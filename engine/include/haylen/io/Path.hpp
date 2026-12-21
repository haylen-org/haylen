#pragma once

#include <string>
#include <string_view>

namespace haylen::io {

// Package paths: relative, separated by forward slashes and never leaving their root folder.
class Path final {
  public:
    // A package holds `haylen.json`, the Lua modules under `source`, the assets under `content` and, for every plugin that `haylen.json` lists, `plugins/<id>/plugin.json` with the Lua modules of the plugin under `plugins/<id>/source`.
    static constexpr std::string_view kAppConfigFile = "haylen.json";
    static constexpr std::string_view kSourceDirectory = "source";
    static constexpr std::string_view kContentDirectory = "content";

    // The folder of the shader packages of 3D that a package carries, with the variants that the features of 3D of the app keep.
    static constexpr std::string_view kShadersDirectory = "haylen-shaders";
    static constexpr std::string_view kPluginsDirectory = "plugins";
    static constexpr std::string_view kPluginManifestFile = "plugin.json";

    // Normalizes a relative package path to forward slashes without empty or `.` segments. Throws `std::invalid_argument` for absolute paths and paths that leave the root.
    [[nodiscard]] static std::string normalize(std::string_view path);

    // Returns the package path of an asset, which lives under the package content folder, or the address of a file of a file system that a plugin mounts as it is, such as `content://media/external/images/12`.
    [[nodiscard]] static std::string asset(std::string_view path);

    // Normalizes the path of an asset like `normalize`, and keeps the address of a file of a file system of a plugin as it is, since only that file system knows what its address means.
    [[nodiscard]] static std::string normalizeAsset(std::string_view path);

    // Returns the scheme of an address, such as `content` for `content://media/external/images/12`, or an empty view for a path of a package.
    [[nodiscard]] static std::string_view scheme(std::string_view path) noexcept;

    // Tells whether a text names a scheme of addresses: a lowercase letter followed by lowercase letters, digits, `+`, `-` or `.`, such as `content` or `picked-file`.
    [[nodiscard]] static bool isScheme(std::string_view text) noexcept;

    // Returns the package path of a file in the folder of a plugin, such as `plugins/ads/plugin.json`.
    [[nodiscard]] static std::string plugin(std::string_view id, std::string_view relative);

    [[nodiscard]] static std::string_view extension(std::string_view path) noexcept;

    // The extension in lowercase, such as `.png` for `art/Hero.PNG`, which the asset types match files by.
    [[nodiscard]] static std::string lowercaseExtension(std::string_view path);
    [[nodiscard]] static std::string_view directory(std::string_view path) noexcept;
    [[nodiscard]] static std::string join(std::string_view folder, std::string_view relative);

    // Tells whether a normalized path lies under a normalized folder. Every path lies under the empty root folder.
    [[nodiscard]] static bool isInside(std::string_view path, std::string_view folder) noexcept;

    // Tells whether a path matches a pattern, where `**` stands for any run of characters across folders, `*` for any run inside one folder and `?` for one character other than `/`.
    [[nodiscard]] static bool matches(std::string_view pattern, std::string_view path) noexcept;
};

} // namespace haylen::io
