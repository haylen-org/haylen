import lzma
import struct
from pathlib import Path, PurePosixPath

import pytest

from haylen.core.errors.damaged_file_error import DamagedFileError
from haylen.toolchains.linux_sysroot import LinuxSysroot
from haylen.toolchains.rpm_package import RpmPackage


class LinuxSysrootTest:
    """The sysroot of Linux holds what a build reads of the pinned packages, in the places where Clang looks, whatever the machine that unpacks them."""

    FILE = 0o100644
    LINK = 0o120777

    @staticmethod
    def entry(name: str, mode: int, content: bytes, node: int = 1, links: int = 1) -> bytes:
        named = name.encode() + b"\0"
        numbers = [node, mode, 0, 0, links, 0, len(content), 0, 0, 0, 0, len(named), 0]
        header = b"070701" + b"".join(f"{number:08x}".encode() for number in numbers) + named
        header += bytes(-len(header) % 4)
        return header + content + bytes(-len(content) % 4)

    @staticmethod
    def package(folder: Path, entries: list[bytes]) -> Path:
        """A package with a signature whose size takes padding, a header and an archive of the entries."""
        archive = b"".join(entries) + LinuxSysrootTest.entry("TRAILER!!!", 0, b"")
        signature = RpmPackage.HEADER + bytes(4) + struct.pack(">II", 1, 3) + bytes(16 + 3)
        signature += bytes(-(RpmPackage.LEAD + len(signature)) % 8)
        header = RpmPackage.HEADER + bytes(4) + struct.pack(">II", 2, 5) + bytes(2 * 16 + 5)
        path = folder / "kit.rpm"
        path.write_bytes(bytes(RpmPackage.LEAD) + signature + header + lzma.compress(archive))
        return path

    def test_places_the_headers_the_libraries_and_the_compiler_where_clang_looks(self, tmp_path: Path):
        entry = LinuxSysrootTest.entry
        toolset = "./opt/rh/gcc-toolset-15/root/usr/lib/gcc/x86_64-redhat-linux/15"
        package = LinuxSysrootTest.package(
            tmp_path,
            [
                entry("./lib64/libc.so.6", LinuxSysrootTest.LINK, b"libc-2.28.so"),
                entry("./usr/lib64/libm.so", LinuxSysrootTest.LINK, b"/lib64/libm.so.6"),
                entry("./usr/include/first.h", LinuxSysrootTest.FILE, b"", node=7, links=2),
                entry("./usr/include/second.h", LinuxSysrootTest.FILE, b"shared", node=7, links=2),
                entry(f"{toolset}/libstdc++.a", LinuxSysrootTest.FILE, b"archive"),
                entry("./usr/lib/.build-id/a3/01", LinuxSysrootTest.LINK, b"../../../bin/ldd"),
                entry("./usr/bin/ldd", LinuxSysrootTest.FILE, b"program"),
            ],
        )
        root = tmp_path / "sysroot"
        for file in RpmPackage(package).files():
            LinuxSysroot.place(file, root)

        found = {path.relative_to(root).as_posix() for path in root.rglob("*") if path.is_symlink() or path.is_file()}
        assert found == {"usr/lib64/libc.so.6", "usr/lib64/libm.so", "usr/include/first.h", "usr/include/second.h", "usr/lib/gcc/x86_64-redhat-linux/15/libstdc++.a"}
        assert (root / "usr" / "lib64" / "libm.so").readlink() == Path("libm.so.6")
        assert (root / "usr" / "include" / "first.h").read_bytes() == b"shared"

    @pytest.mark.parametrize("data", [b"", bytes(200), bytes(96) + RpmPackage.HEADER + bytes(4) + b"\xff" * 8])
    def test_a_damaged_package_is_refused(self, tmp_path: Path, data: bytes):
        path = tmp_path / "kit.rpm"
        path.write_bytes(data)
        with pytest.raises(DamagedFileError, match="is damaged or no package of RPM"):
            list(RpmPackage(path).files())

    def test_no_file_of_a_package_leaves_the_sysroot(self, tmp_path: Path):
        package = LinuxSysrootTest.package(tmp_path, [LinuxSysrootTest.entry("./usr/include/../../../escaped.h", LinuxSysrootTest.FILE, b"out")])
        with pytest.raises(DamagedFileError):
            list(RpmPackage(package).files())

    def test_the_two_architectures_pin_the_same_packages(self):
        packages = LinuxSysroot.pins()["packages"]
        names = [{PurePosixPath(package["path"]).name.rsplit("-", 2)[0] for package in packages[architecture]} for architecture in ("x86_64", "arm64")]
        assert names[0] == names[1]
