from collections.abc import Iterable

from haylen.native.elf_file import ElfFile


class AndroidLibraryCheck:
    """Checks the system libraries that the library of an app, `haylen-app`, needs against the ones that the engine lists for Android, from the entries `DT_NEEDED` of its dynamic section. The engine links them with `--as-needed`, so the library records only the libraries whose symbols it uses, and a listed library that it does not need is one the engine links without using. A library that holds only the engine, the one of a Lua app whose plugins link no engine part, also needs no library that the list lacks."""

    # The libraries that the clang driver of the NDK adds to the link of every shared library: the C library, the math library and the dynamic loader, which the engine needs without listing them.
    TOOLCHAIN = ("libc.so", "libm.so", "libdl.so")
    LIST = "HAYLEN_ANDROID_LIBRARIES"
    LIST_FILE = "engine/cmake/haylen-app.cmake"

    @staticmethod
    def problems(library: ElfFile, abi: str, listed: Iterable[str], engine_only: bool) -> list[str]:
        """The listed libraries that the library does not need and, for a library that holds only the engine, the libraries that it needs without a place in the list, named by their files, such as `libmediandk.so`."""
        needed = library.needed_libraries()
        files = [f"lib{name}.so" for name in listed]
        problems = []
        unused = [name for name in files if name not in needed]
        if unused:
            names = ", ".join(f'"{name}"' for name in unused)
            problems.append(
                f'The engine links {names} on Android, while {library.origin} of "{abi}" uses none of their symbols. Remove them from "{AndroidLibraryCheck.LIST}" in `{AndroidLibraryCheck.LIST_FILE}` and from `docs/tools/build.md`.'
            )
        unlisted = [name for name in sorted(needed) if name not in files and name not in AndroidLibraryCheck.TOOLCHAIN]
        if engine_only and unlisted:
            names = ", ".join(f'"{name}"' for name in unlisted)
            problems.append(
                f'The engine in {library.origin} of "{abi}" needs {names}, which "{AndroidLibraryCheck.LIST}" in `{AndroidLibraryCheck.LIST_FILE}` does not list. List them there with the reason in `docs/tools/build.md`, or remove the code that uses them.'
            )
        return problems
