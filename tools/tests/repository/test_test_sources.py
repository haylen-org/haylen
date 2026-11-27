from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class TestSourceTest:
    """Every GoogleTest source of the engine builds into a test program, so a test file that no CMake list names never passes by never running."""

    ROOTS = ("engine/tests", "engine/lua/tests")

    @staticmethod
    def read_lists(*patterns: str) -> str:
        return "\n".join((Repository.ROOT / name).read_text(encoding="utf-8") for name in TrackedFiles.names(*patterns))

    def test_every_test_source_is_listed_in_cmake(self):
        root_lists = {root: TestSourceTest.read_lists(f"{root}/*CMakeLists.txt", f"{root}/*.cmake") for root in TestSourceTest.ROOTS}
        engine_lists = TestSourceTest.read_lists("engine/*CMakeLists.txt", "engine/*.cmake")
        unlisted = []
        for name in TrackedFiles.names(*(f"{root}/*Tests.{extension}" for root in TestSourceTest.ROOTS for extension in ("cpp", "mm"))):
            root = next(each for each in TestSourceTest.ROOTS if name.startswith(each + "/"))
            in_root = name.removeprefix(root + "/")
            in_engine = name.removeprefix("engine/")
            if in_root not in root_lists[root] and in_engine not in engine_lists:
                unlisted.append(name)
        assert unlisted == []
