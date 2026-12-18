import re

from haylen.core.repository import Repository


class HeadlessRuntimeTest:
    """The headless platform runs its apps through the native host, the player and the process of every platform, so it never holds a host of its own that would let the tests, the headless player and the benchmarks play apps another way."""

    FOLDER = Repository.ENGINE / "src" / "platform" / "headless"
    CLASS = re.compile(r"\b(?:class|struct)\s+(\w+)(?:\s+final)?\s*:\s*([^{;]+)\{")
    HOST = re.compile(r"\b(?:platform::)?(?:Native)?Host\b")

    @staticmethod
    def hosts(text: str) -> list[str]:
        """The classes of a source that derive from the host or from the native host."""
        return [name for name, bases in HeadlessRuntimeTest.CLASS.findall(text) if HeadlessRuntimeTest.HOST.search(bases)]

    def test_no_class_of_the_headless_platform_derives_from_the_host(self):
        found = []
        for path in sorted(HeadlessRuntimeTest.FOLDER.rglob("*")):
            if path.suffix not in {".cpp", ".hpp"}:
                continue
            found += [f"{path.relative_to(Repository.ROOT).as_posix()}: {name}" for name in HeadlessRuntimeTest.hosts(path.read_text(encoding="utf-8"))]
        assert found == []

    def test_the_scan_finds_every_way_to_derive_from_the_host(self):
        source = "class A final : public Host {\n};\nclass B : public platform::NativeHost, public Other {\n};\nstruct C : NativeHost {\n};\nclass D final : public port::PlatformService, public NativeWindow {\n};\nclass E : public HostTools {\n};\n"
        assert HeadlessRuntimeTest.hosts(source) == ["A", "B", "C"]
