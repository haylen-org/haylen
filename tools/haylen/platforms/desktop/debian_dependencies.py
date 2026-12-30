from collections.abc import Collection
from pathlib import Path
from types import MappingProxyType

from haylen.native.c_library_check import CLibraryCheck
from haylen.native.elf_file import ElfFile


class DebianDependencies:
    """The packages of Debian that a `.deb` depends on: the C library in the oldest version that the app runs on, those of the other libraries of the system that the app links and those that its plugins require. The other libraries carry no version, since the app builds against the old ones of the sysroot, which every distribution with that C library holds, while the machine that packs the app knows only its own."""

    C_LIBRARY = "libc6"
    # The parts of the C library, which its package holds.
    C_LIBRARY_FILES = frozenset({"libanl", "libc", "libdl", "libm", "libmvec", "libpthread", "libresolv", "librt", "libutil"})
    LOADER = "ld-linux"
    # The packages that hold a library under another name than the one that Debian derives from the name of its file.
    PACKAGES = MappingProxyType(
        {
            "libGLESv1_CM.so.1": "libgles1",
            "libGLESv2.so.2": "libgles2",
            "libGLdispatch.so.0": "libglvnd0",
            "libcrypt.so.1": "libcrypt1 | libc6 (<< 2.30)",
            "libgcc_s.so.1": "libgcc-s1 | libgcc1",
            "libgio-2.0.so.0": "libglib2.0-0",
            "libglib-2.0.so.0": "libglib2.0-0",
            "libgmodule-2.0.so.0": "libglib2.0-0",
            "libgobject-2.0.so.0": "libglib2.0-0",
            "libgthread-2.0.so.0": "libglib2.0-0",
        }
    )

    @staticmethod
    def find(app: Path, minimum: str, required: tuple[str, ...], brought: Collection[str]) -> str:
        """The dependencies of the app of a folder in the form of the field `Depends`, where `required` names the packages that its plugins require and `brought` the libraries of those packages."""
        own = {path.name for path in app.rglob("*")}
        linked = {name for path in app.rglob("*") if CLibraryCheck.is_elf(path) for name in ElfFile.read(path).needed_libraries()}
        packages = sorted({DebianDependencies.package(name) for name in linked - own - set(brought) if not DebianDependencies.is_c_library(name)})
        return ", ".join(dict.fromkeys((f"{DebianDependencies.C_LIBRARY} (>= {minimum})", *packages, *required)))

    @staticmethod
    def is_c_library(name: str) -> bool:
        return name.startswith(DebianDependencies.LOADER) or name.partition(".so")[0] in DebianDependencies.C_LIBRARY_FILES

    @staticmethod
    def package(name: str) -> str:
        """The package of a library, whose name the policy of Debian derives from the file: `libXrandr.so.2` is in `libxrandr2`, and a dash parts two digits, as in `libx11-6`."""
        if name in DebianDependencies.PACKAGES:
            return DebianDependencies.PACKAGES[name]
        library, _, version = name.partition(".so")
        library = library.lower().replace("_", "-")
        version = version.removeprefix(".")
        return f"{library}-{version}" if version and library[-1].isdigit() else f"{library}{version}"
