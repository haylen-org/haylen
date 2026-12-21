#include "gpu/apple/GpuTestApp.hpp"

#import <UIKit/UIKit.h>

#include <cstdlib>

namespace haylen::test {

int GpuTestApp::run(int argc, char* argv[], Program start) {
    argumentCount = argc;
    arguments = argv;
    program = start;
    return UIApplicationMain(argc, argv, nil, nil);
}

void GpuTestApp::runProgram() {
    std::exit(program(argumentCount, arguments));
}

} // namespace haylen::test
