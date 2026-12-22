import re
import tomllib
from pathlib import PurePosixPath

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class VersionTest:
    """The file `engine/VERSION` holds the version of Haylen, and every build and test takes it from there, so a new version changes one file and the `pyproject.toml` of each Python package of the repository, the tooling, the test port and the tool extensions of the plugin template and the samples, with its `uv.lock`, which repeats it and builds with the one build backend of the tooling. The guides and the plan, which show the output of commands and tell of releases, may show it as text."""

    # The file that holds the version, the files of each Python package that repeat it, and the pages whose text shows it in the output of commands.
    HOLDERS = ("engine/VERSION",)
    PACKAGE_FILES = ("pyproject.toml", "uv.lock")
    SHOWN = ("AGENTS.md", "KANBAN.md", "docs/")

    @staticmethod
    def copies(text: str, version: str) -> list[int]:
        """The lines of a text that hold the version as a version of its own, rather than as a part of a longer number."""
        copy = re.compile(rf"(?<![\w.]){re.escape(version)}(?![\w]|\.\d)")
        return [number for number, line in enumerate(text.splitlines(), 1) if copy.search(line)]

    @staticmethod
    def project(name: str) -> dict:
        return tomllib.loads((Repository.ROOT / name).read_text(encoding="utf-8"))

    def test_every_package_carries_the_version_of_the_engine(self):
        # The build backend of uv reads the version of a package only from its own file, so each one repeats the version that `engine/VERSION` holds.
        names = TrackedFiles.names("pyproject.toml", "*/pyproject.toml")
        assert len(names) > 1
        assert {name: VersionTest.project(name)["project"]["version"] for name in names} == dict.fromkeys(names, Repository.engine_version())

    def test_every_package_builds_with_the_build_backend_of_the_tooling(self):
        names = TrackedFiles.names("pyproject.toml", "*/pyproject.toml")
        backend = VersionTest.project("pyproject.toml")["build-system"]
        assert {name: VersionTest.project(name)["build-system"] for name in names} == dict.fromkeys(names, backend)

    def test_no_other_file_copies_the_version(self):
        version = Repository.engine_version()
        assert VersionTest.copies(f'ENGINE_VERSION = "{version}"', version) == [1]
        assert VersionTest.copies(f"SwiftShader 4.{version}, 10.{version} and {version}.4", version) == []
        packages = {PurePosixPath(name).parent for name in TrackedFiles.names("pyproject.toml", "*/pyproject.toml")}
        copying = []
        for name in TrackedFiles.names():
            path = PurePosixPath(name)
            if name in VersionTest.HOLDERS or name.startswith(VersionTest.SHOWN) or (path.name in VersionTest.PACKAGE_FILES and path.parent in packages):
                continue
            content = (Repository.ROOT / name).read_bytes()
            if b"\0" not in content:
                copying += [f"{name}:{number}" for number in VersionTest.copies(content.decode("utf-8", errors="replace"), version)]
        assert copying == []
