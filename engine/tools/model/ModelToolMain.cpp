#include <iostream>
#include <string>
#include <vector>

#include "model/ModelTool.hpp"

// Entry point of `haylen-model`, which runs the command line it was given.
int main(int argc, char* argv[]) {
    return haylen::tools::model::ModelTool(std::cout, std::cerr).run(std::vector<std::string>(argv + 1, argv + argc));
}
