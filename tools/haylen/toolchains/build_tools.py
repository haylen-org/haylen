from haylen.toolchains.path_tool import PathTool


class BuildTools:
    """The build tools of the path that every build of the engine and of native apps runs. CMake with CTest, Ninja and clang-format are pinned in the locked development group of the tooling, which uv puts on the path of every command that runs through it."""

    LOCKED = 'It comes with the development group of the tooling, so run "haylen" through its launcher, or run "uv sync" in the folder of the engine.'

    CMAKE = PathTool("cmake", LOCKED)
    CTEST = PathTool("ctest", LOCKED)
    NINJA = PathTool("ninja", LOCKED)
    CLANG_FORMAT = PathTool("clang-format", LOCKED)
    PERL = PathTool("perl", "Install Strawberry Perl from `https://strawberryperl.com`, with which OpenSSL configures its build on Windows.")
    NASM = PathTool("nasm", "Install NASM, which Strawberry Perl carries in its folder `c/bin` and which assembles OpenSSL on Windows, and put its folder on the path.")
    UV = PathTool("uv", "Install uv from `https://docs.astral.sh/uv`, which runs the tooling and which the engine tests run the tooling with.")
