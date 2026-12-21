#include "gpu/apple/GpuTestApp.hpp"

#import <UIKit/UIKit.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

#include "gpu/support/GpuTestFiles.hpp"

namespace haylen::test {

// The program takes every argument but the option of the shown results and its file.
int GpuTestApp::run(int argc, char* argv[], Program start) {
    program = start;
    arguments.assign(argv, argv + argc);
    if (argc >= 3 && argv[1] == kShowResults) {
        shownFile = argv[2];
        arguments.erase(arguments.begin() + 1, arguments.begin() + 3);
    }

    arguments.push_back(nullptr);
    return UIApplicationMain(argc, argv, nil, nil);
}

// A file that the program did not write shows as empty, and the status tells why.
GpuTestApp::Results GpuTestApp::runProgram() {
    const int status = program(static_cast<int>(arguments.size()) - 1, arguments.data());
    if (!shownFile) {
        std::exit(status);
    }

    std::ifstream file(GpuTestFiles::getOutputDirectory() / *shownFile);
    std::string text(std::istreambuf_iterator<char>(file), {});
    return {status, std::move(text)};
}

} // namespace haylen::test
