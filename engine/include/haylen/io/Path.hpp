#pragma once

#include <string>
#include <string_view>

namespace haylen::io {

// Package paths: relative, separated by forward slashes and never leaving their root folder.
class Path final {
  public:
    // A package holds `haylen.json`, the Lua modules under `source`, the assets under `content` and, for every plugin that `haylen.json` lists, `plugins/<id>/plugin.json` with the Lua modules of the plugin under `plugins/<id>/source` and its assets under `plugins/<id>/content`.
    static constexpr std::string_view kAppConfigFile = "haylen.json";
    static constexpr std::string_view kSourceDirectory = "source";
    static constexpr std::string_view kContentDirectory = "content";

    // The folder of the shader packages of 3D that a package carries, with the variants that the features of 3D of the app keep.
    static constexpr std::string_view kShadersDirectory = "haylen-shaders";

    // The index of the ids of the assets that a package carries, which the tooling writes from the files `<asset>.id` beside the assets.
    static constexpr std::string_view kAssetIdsFile = "haylen-asset-ids.json";
    static constexpr std::string_view kPluginsDirectory = "plugins";
    static constexpr std::string_view kPluginManifestFile = "plugin.json";

    // Normalizes a relative package path to forward slashes without empty or `.` segments. Throws `std::invalid_argument` for absolute paths and paths that leave the root.
    [[nodiscard]] static std::string normalize(std::string_view path);

    // The start of the path of an asset of a plugin, such as `@ocean-kit/models/buoy.glb`, which names the plugin and a file of its content folder.
    static constexpr char kPluginAssetPrefix = '@';

    // Returns the package path of an asset, which lives under the content folder of the package, or of the plugin that its prefix names, such as `plugins/ocean-kit/content/models/buoy.glb` for `@ocean-kit/models/buoy.glb`, or the address of a file of a file system that a plugin mounts as it is, such as `content://media/external/images/12`. Throws `std::invalid_argument` for an empty path, a path of a plugin without a file after the plugin and a path that leaves its content folder.
    [[nodiscard]] static std::string asset(std::string_view path);

    // Returns the package path of a folder of assets, such as `content/models` for `models` and `plugins/ocean-kit/content` for `@ocean-kit`. Throws `std::invalid_argument` as `asset` does.
    [[nodiscard]] static std::string assetFolder(std::string_view path);

    // Normalizes the path of an asset like `normalize`, inside the content folder of the plugin that its prefix names, and keeps the address of a file of a file system of a plugin as it is, since only that file system knows what its address means.
    [[nodiscard]] static std::string normalizeAsset(std::string_view path);

    // Returns the asset that a package path holds, such as `models/boat.glb` for `content/models/boat.glb` and `@ocean-kit/models/buoy.glb` for `plugins/ocean-kit/content/models/buoy.glb`, or an empty text for a file that is no asset.
    [[nodiscard]] static std::string findAsset(std::string_view path);

    // Tells whether a normalized package path is the content folder of the app or of a plugin or lies under one, which a protected release keeps in its content domain.
    [[nodiscard]] static bool isContent(std::string_view path) noexcept;

    // Returns the id of the plugin whose content the path of an asset names, such as `ocean-kit` for `@ocean-kit/models/buoy.glb`, or an empty view for an asset of the app.
    [[nodiscard]] static std::string_view getAssetPlugin(std::string_view path) noexcept;

    // Returns the scheme of an address, such as `content` for `content://media/external/images/12`, or an empty view for a path of a package.
    [[nodiscard]] static std::string_view scheme(std::string_view path) noexcept;

    // Tells whether a text names a scheme of addresses: a lowercase letter followed by lowercase letters, digits, `+`, `-` or `.`, such as `content` or `picked-file`.
    [[nodiscard]] static bool isScheme(std::string_view text) noexcept;

    // Tells whether a text is the id of a plugin that an app lists, which names its folder in the package.
    [[nodiscard]] static bool isPluginId(std::string_view text) noexcept;

    // Returns the package path of a file in the folder of a plugin, such as `plugins/ads/plugin.json`.
    [[nodiscard]] static std::string plugin(std::string_view id, std::string_view relative);

    [[nodiscard]] static std::string_view extension(std::string_view path) noexcept;

    // Tells whether a text is the suffix of a kind of file, a dot followed by letters and digits, such as `.tinyc`.
    [[nodiscard]] static bool isSuffix(std::string_view text) noexcept;

    // The extension in lowercase, such as `.png` for `art/Hero.PNG`, which the asset types match files by.
    [[nodiscard]] static std::string lowercaseExtension(std::string_view path);

    // Returns the folder of a file, which is empty for a file of the root, such as `@ocean-kit/models` for `@ocean-kit/models/buoy.gltf` and `storage://levels` for `storage://levels/forest.tmj`.
    [[nodiscard]] static std::string_view directory(std::string_view path) noexcept;

    // Returns the path of a file that another file names by its place beside it, in the folder that `directory` returns: of the package, of the content of a plugin or of the addresses of a file system. Throws `std::invalid_argument` for a path that leaves the package, the content of the plugin, the file system or the server.
    [[nodiscard]] static std::string join(std::string_view folder, std::string_view relative);

    // Tells whether a normalized path lies under a normalized folder. Every path lies under the empty root folder.
    [[nodiscard]] static bool isInside(std::string_view path, std::string_view folder) noexcept;

    // Tells whether a path matches a pattern, where `**` stands for any run of characters across folders, `*` for any run inside one folder and `?` for one character other than `/`. The suffix of a file matches in any case.
    [[nodiscard]] static bool matches(std::string_view pattern, std::string_view path) noexcept;

  private:
    // The part of an address before its folders, such as `storage://` or `https://example.com`, or an empty view for a path of a package.
    [[nodiscard]] static std::string_view addressRoot(std::string_view path) noexcept;

    // The id of the plugin whose content folder holds a normalized package path.
    [[nodiscard]] static std::string_view getContentPlugin(std::string_view path) noexcept;

    // The id of the plugin that the path of an asset of a plugin names, which throws `std::invalid_argument` for a path that names no plugin.
    [[nodiscard]] static std::string_view readAssetPlugin(std::string_view path);

    // The part of the path of an asset of a plugin after the prefix and the id of the plugin.
    [[nodiscard]] static std::string_view getPluginRelative(std::string_view path, std::string_view id) noexcept;

    // The first letter of the rest of a path or a pattern, in lowercase within its suffix of `suffix` bytes.
    [[nodiscard]] static char frontOf(std::string_view rest, std::size_t suffix) noexcept;

    // Matches the rests of a pattern and of a path, whose suffixes have the given sizes in bytes.
    [[nodiscard]] static bool matchesRest(std::string_view pattern, std::size_t patternSuffix, std::string_view path, std::size_t pathSuffix) noexcept;
};

} // namespace haylen::io
