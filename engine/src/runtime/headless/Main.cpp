#include <cstdio>
#include <optional>

#include "runtime/ProcessorCheck.hpp"
#include "runtime/headless/Player.hpp"

int main(int argc, char** argv) {
    if (!haylen::platform::ProcessorCheck::require()) {
        return 1;
    }

    const std::optional<haylen::platform::headless::Player::Options> options = haylen::platform::headless::Player::parse(argc, argv);
    if (!options) {
        std::fprintf(stderr, "Usage: \"haylen-headless <app folder or zip> [--frames <count>] [--dev] [-- <arguments of the app>]\".\n");
        return 2;
    }

    return haylen::platform::headless::Player::run(*options);
}
