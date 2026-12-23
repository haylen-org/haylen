import re

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class SourceLayoutTest:
    """Apps include only the public headers of the engine, so every sample and template builds against an installed SDK."""

    APP_SUFFIXES = (".c", ".cpp", ".h", ".hpp", ".m", ".mm")
    QUOTED_INCLUDE = re.compile(r'^\s*#\s*(?:include|import)\s*"([^"]+)"', re.MULTILINE)

    @staticmethod
    def private_include(included: str) -> bool:
        """Whether a quoted include of an app reaches a header of the engine that is not public, where the test kit that the tests of plugins include is public too."""
        if included.startswith("haylen/"):
            return not any((root / included).is_file() for root in (Repository.ENGINE / "include", Repository.ENGINE / "lua" / "include", Repository.ENGINE / "test" / "include"))
        return any((root / included).is_file() for root in (Repository.ENGINE / "src", Repository.ENGINE / "lua" / "src"))

    def test_apps_include_only_the_public_headers_of_the_engine(self):
        assert SourceLayoutTest.private_include("core/EngineState.hpp")
        assert SourceLayoutTest.private_include("haylen/core/EngineState.hpp")
        assert not SourceLayoutTest.private_include("haylen/core/Engine.hpp")
        assert not SourceLayoutTest.private_include("haylen/test/PluginHarness.hpp")
        including = []
        for name in TrackedFiles.names("samples", "templates"):
            if name.endswith(SourceLayoutTest.APP_SUFFIXES):
                text = (Repository.ROOT / name).read_text(encoding="utf-8")
                including += [f"{name}: {included}" for included in SourceLayoutTest.QUOTED_INCLUDE.findall(text) if SourceLayoutTest.private_include(included)]
        assert including == []
