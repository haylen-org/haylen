import hashlib
import json
import os
import shutil
import stat
from pathlib import Path, PurePosixPath
from typing import ClassVar

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.download import Download
from haylen.toolchains.rpm_package import RpmPackage


class LinuxSysroot:
    """The sysroot that the engine SDK, the apps, the dedicated servers and the native libraries of plugins of Linux build against: the headers and the libraries of a distribution with an old C library and the C++ library of a new compiler built for it. A program needs a C library as new as the one it links, so these programs start on that distribution and on every newer one, whatever the machine that builds them. The file `engine/cmake/haylen-linux-sysroot.json` pins every package of it by its SHA-256, and the first build unpacks them into `.tools`."""

    PIN = Repository.ENGINE / "cmake" / "haylen-linux-sysroot.json"
    TOOLCHAIN = Repository.ENGINE / "cmake" / "haylen-linux.toolchain.cmake"
    # The compilers of the distribution come in a folder of their own, whose files the sysroot holds in the places of the system, where Clang finds them.
    COMPILER_ROOT = PurePosixPath("/opt/rh")
    # What a build reads: the headers, the libraries and the files of `pkg-config`.
    KEPT: ClassVar[tuple[PurePosixPath, ...]] = tuple(PurePosixPath(path) for path in ("/usr/include", "/usr/lib", "/usr/lib64", "/usr/share/pkgconfig"))
    # Links to every program and library by its build, which only debuggers read.
    BUILDS = ".build-id"
    LINKS: ClassVar[dict[str, str]] = {"lib": "usr/lib", "lib64": "usr/lib64"}

    @staticmethod
    def pins() -> dict[str, object]:
        return json.loads(LinuxSysroot.PIN.read_text(encoding="utf-8"))

    @staticmethod
    def c_library() -> str:
        """The version of glibc of the sysroot, the oldest one that the apps of Linux run on."""
        return str(LinuxSysroot.pins()["glibc"])

    @staticmethod
    def folder() -> Path:
        """The folder of the sysroot of this machine, named after everything that makes it."""
        key = hashlib.sha256(LinuxSysroot.PIN.read_bytes() + LinuxSysroot.TOOLCHAIN.read_bytes()).hexdigest()[:12]
        return Repository.TOOLS / f"linux-sysroot-{key}-{Host.architecture()}"

    @staticmethod
    def toolchain(context: ToolingContext) -> Path | None:
        """The toolchain file of CMake of the sysroot, which unpacks on the first build, or nothing on other systems than Linux."""
        if Host.system() != "linux":
            return None
        folder = LinuxSysroot.folder()
        toolchain = folder / "haylen.toolchain.cmake"
        if not toolchain.is_file():
            LinuxSysroot.unpack(context, folder, toolchain.name)
        return toolchain

    @staticmethod
    def libraries(context: ToolingContext) -> frozenset[str]:
        """The names of the shared libraries that a build may link, which every distribution that an app runs on holds."""
        toolchain = LinuxSysroot.toolchain(context)
        if toolchain is None:
            raise MissingToolchainError("Only a Linux machine holds the sysroot of Linux, which tells the libraries that an app may link.")
        folders = (toolchain.parent / "usr" / name for name in ("lib", "lib64"))
        return frozenset(path.name for folder in folders for path in folder.glob("*.so*"))

    @staticmethod
    def unpack(context: ToolingContext, folder: Path, toolchain: str) -> None:
        """Downloads the packages and unpacks what a build reads of them, into a folder that takes its name once it is whole."""
        pins = LinuxSysroot.pins()
        packages = pins["packages"].get(Host.architecture())
        if packages is None:
            known = " and ".join(f'"{name}"' for name in pins["packages"])
            raise MissingToolchainError(f'The sysroot of Linux exists for {known}, and this machine is "{Host.architecture()}".')

        partial = folder.with_name(f"{folder.name}.{os.getpid()}.part")
        Folders.remove(partial)
        (partial / "usr" / "lib").mkdir(parents=True)
        (partial / "usr" / "lib64").mkdir()
        for name, target in LinuxSysroot.LINKS.items():
            (partial / name).symlink_to(target)
        try:
            for package in packages:
                archive = partial / PurePosixPath(package["path"]).name
                LinuxSysroot.download(context, pins["mirrors"], package, archive)
                for file in RpmPackage(archive).files():
                    LinuxSysroot.place(file, partial)
                archive.unlink()
            shutil.copy2(LinuxSysroot.TOOLCHAIN, partial / toolchain)
        except BaseException:
            shutil.rmtree(partial, ignore_errors=True)
            raise
        if folder.is_dir():
            # Another command unpacked the same sysroot meanwhile.
            shutil.rmtree(partial)
            return
        partial.replace(folder)

    @staticmethod
    def download(context: ToolingContext, mirrors: list[str], package: dict[str, str], archive: Path) -> None:
        """Downloads a package from the first mirror that still has it, since a mirror drops the packages that a newer one replaced."""
        for mirror in mirrors[:-1]:
            try:
                Download.file(f"{mirror}{package['path']}", archive, package["sha256"], context.terminal)
                return
            except MissingToolchainError as error:
                context.terminal.note(error.message)
        Download.file(f"{mirrors[-1]}{package['path']}", archive, package["sha256"], context.terminal)

    @staticmethod
    def place(file: RpmPackage.File, root: Path) -> None:
        """Writes a file or a link of a package into the sysroot when a build reads its place."""
        path = LinuxSysroot.moved(file.path)
        if LinuxSysroot.BUILDS in path.parts or not any(path.is_relative_to(kept) for kept in LinuxSysroot.KEPT):
            return
        target = root / path.relative_to("/")
        target.parent.mkdir(parents=True, exist_ok=True)
        if stat.S_ISREG(file.mode):
            target.write_bytes(file.content)
            return
        named = PurePosixPath(file.content.decode("utf-8"))
        # A link from the root of the system would leave the sysroot, so it counts from its own folder.
        if named.is_absolute():
            named = PurePosixPath(os.path.relpath(LinuxSysroot.moved(named), path.parent))
        target.unlink(missing_ok=True)
        target.symlink_to(named)

    @staticmethod
    def moved(path: PurePosixPath) -> PurePosixPath:
        """The place of a file in the sysroot, whose compiler and whose folders `/lib` and `/lib64` lie under `/usr`."""
        if path.is_relative_to(LinuxSysroot.COMPILER_ROOT) and len(path.parts) > 5:
            return PurePosixPath("/", *path.parts[5:])
        if len(path.parts) > 1 and path.parts[1] in LinuxSysroot.LINKS:
            return PurePosixPath("/usr", *path.parts[1:])
        return path
