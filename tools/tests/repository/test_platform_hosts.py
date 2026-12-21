import re

from haylen.core.repository import Repository


class PlatformHostsTest:
    """The engine gets no host object, since the player hands every engine the kernel, the window, the launches and the GPU device it runs on, so no folder of the platform holds the header of a host or a class that derives from one, which would let a platform or the headless platform play apps another way than through the services of the contract."""

    FOLDERS = (Repository.ENGINE / "src" / "platform", Repository.ENGINE / "src" / "runtime")
    HEADERS = frozenset({"Host.hpp", "NativeHost.hpp"})
    SUFFIXES = frozenset({".h", ".hpp", ".cpp", ".mm"})
    CLASS = re.compile(r"\b(?:class|struct)\s+(\w+)(?:\s+final)?\s*:\s*([^{;]+)\{")
    HOST = re.compile(r"\b(?:platform::)?(?:Native)?Host\b")

    @staticmethod
    def hosts(text: str) -> list[str]:
        """The classes of a source that derive from a class named `Host` or `NativeHost`."""
        return [name for name, bases in PlatformHostsTest.CLASS.findall(text) if PlatformHostsTest.HOST.search(bases)]

    def test_no_platform_folder_holds_the_header_of_a_host(self):
        found = sorted(path.relative_to(Repository.ROOT).as_posix() for folder in PlatformHostsTest.FOLDERS for path in folder.rglob("*") if path.name in PlatformHostsTest.HEADERS)
        assert found == []

    def test_no_class_of_a_platform_folder_derives_from_a_host(self):
        found = []
        for path in sorted(path for folder in PlatformHostsTest.FOLDERS for path in folder.rglob("*")):
            if path.suffix not in PlatformHostsTest.SUFFIXES:
                continue
            found += [f"{path.relative_to(Repository.ROOT).as_posix()}: {name}" for name in PlatformHostsTest.hosts(path.read_text(encoding="utf-8"))]
        assert found == []

    def test_the_scan_finds_every_way_to_derive_from_a_host(self):
        source = "class A final : public Host {\n};\nclass B : public platform::NativeHost, public Other {\n};\nstruct C : NativeHost {\n};\nclass D final : public sdl::Host {\n};\nclass E final : public NativeWindow {\n};\nclass F : public HostTools {\n};\n"
        assert PlatformHostsTest.hosts(source) == ["A", "B", "C", "D"]
