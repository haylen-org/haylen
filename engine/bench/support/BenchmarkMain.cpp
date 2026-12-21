#include "support/BenchmarkProgram.hpp"

// Entry point of a benchmark that runs as a program.
int main(int argc, char** argv) {
    return haylen::bench::BenchmarkProgram::run(argc, argv);
}
