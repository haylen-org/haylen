#pragma once

namespace haylen::test {

// The software adapter of Direct3D that the tests draw on in place of the one of Windows, which the environment variable `HAYLEN_TEST_GPU_SOFTWARE_LIBRARY` names by its full path, as `haylen engine test --gpu` sets it.
class SoftwareAdapter final {
  public:
    SoftwareAdapter() = delete;

    // Loads the library before the first device looks for a software adapter, since Direct3D takes the one that the process already holds, and does nothing without the variable or on another system. Throws `std::runtime_error` when Windows does not load it.
    static void load();
};

} // namespace haylen::test
