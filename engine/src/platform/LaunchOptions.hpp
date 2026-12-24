#pragma once

#include <string>
#include <vector>

namespace haylen::platform {

// What the command line of a launch asks the player for: the package to play, or none for the bundled one, whether it plays in development, which only `--dev` turns on and shipped apps never pass, the address of the development server that `--dev-server` gives, the folders where `native.load` looks first, which `--native` names, the folder with the notices of the app that `--licenses` names, which the development tools write for an app that plays in the player of the SDK, the list of the libraries of the plugins of the app that `--plugins` names, the graphics API that `--graphics-api` names, which the web page passes the same way, the link of `--link` that opened the app, or the URL of the file of `--file` that opened it, which travels as a link, and the arguments of the app, every argument after `--`, which the player never reads. Options of the system start with one dash and take a value, such as the `-apple::Languages (pt-BR)` of a launch on Apple platforms or the `-NSDocumentRevisionsDebugMode YES` that Xcode passes, so the player leaves both to the system. The arguments that no option of the player takes, those of the system among them, stand in `ignored`, for a player that nothing but a person or a script starts and that refuses them.
struct LaunchOptions {
    std::string package;
    bool development = false;
    std::string developmentServer;
    std::vector<std::string> nativeFolders;
    std::string licenses;
    std::string plugins;
    std::string graphicsApi;
    std::string link;
    std::vector<std::string> arguments;
    std::vector<std::string> ignored;

    [[nodiscard]] static LaunchOptions parse(int argc, char** argv);
};

} // namespace haylen::platform
