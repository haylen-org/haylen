import re
from pathlib import PurePosixPath
from types import MappingProxyType

from haylen.core.repository import Repository
from tests.support.engine_sources import EngineSources


class EngineTestsTest:
    """The engine tests mirror the code they test and keep one name for their files and suites: a test file sits in the folder of its code and is named `<Subject>Tests.cpp`, a suite takes its subject with the suffix `Test` and, in a folder of 2D or 3D, the dimension of its type, the suites of `haylen-lua-tests` never repeat `Lua`, no test is disabled, a suite of several types names each type, a test skips only with the sentence that says what the platform or the hardware lacks, and every loop that waits by time ends by a deadline or a count."""

    PROGRAMS = ("engine/tests/", "engine/lua/tests/")
    LUA_PROGRAM = "engine/lua/tests/"
    CODE = ("engine/src/", "engine/include/haylen/", "engine/lua/src/", "engine/lua/include/haylen/lua/", "engine/test/include/haylen/", "engine/tools/")
    # The folders of a test program that hold no tests of a folder of the code: its helpers, data, fuzzers, native test library, consumer project, the runners of the UI tests on devices and the hosts of the GPU tests on each platform.
    SUPPORT = ("support/", "data/", "fuzz/", "native/", "consumer/", "devices/", "gpu/android/", "gpu/apple/", "gpu/web/", "gpu/support/")
    # The readers of formats that are 2D or 3D by nature keep their names, as their namespaces do.
    UNDIMENSIONED = ("2d/tiled/", "3d/gltf/")
    SUITE = re.compile(r"^\s*(?:TEST|TEST_F|TEST_P|TYPED_TEST|TYPED_TEST_P)\(\s*(\w+)\s*,\s*(\w+)", re.MULTILINE)
    TYPED_SUITE = re.compile(r"^\s*(TYPED_TEST_SUITE|INSTANTIATE_TYPED_TEST_SUITE_P)\(([^;]*)\);", re.MULTILINE)
    # The arguments of the macros that give a suite its types, whose last one is the class that names each type.
    TYPED_SUITE_ARGUMENTS = MappingProxyType({"TYPED_TEST_SUITE": 3, "INSTANTIATE_TYPED_TEST_SUITE_P": 4})
    SKIP = re.compile(r"\bGTEST_SKIP\(\)(?!\s*<<)")
    WAIT = re.compile(r"\bsleep_for\s*\(|\bsleep_until\s*\(|\bthis_thread::yield\s*\(|\bEventLoop::yield\s*\(")
    LOOP = re.compile(r"^\s*(?:\}\s*)?(?:while\s*\(|for\s*\(|do\s*\{)")
    # A lambda or a function starts a scope of its own, so a loop around it is not the loop of the wait inside it.
    SCOPE = re.compile(r"\]\s*(?:\([^)]*\))?\s*(?:mutable\s*)?(?:->\s*[\w:<>]+\s*)?\{\s*$|\)\s*(?:const\s*)?(?:noexcept\s*)?(?:override\s*)?\{\s*$")
    CONTROL = re.compile(r"^\s*(?:\}\s*)?(?:if|else|switch|try|catch)\b")
    BOUND = re.compile(r"deadline|steady_clock|Until\(|\bfor\s*\([^;]*;[^;]*\b\w+\s*<\s*[\w:.()]+|\bfor\s*\(\s*(?:const\s+)?[\w:<>&\s*]+\s:\s")
    # The threads that stand for a device or a server of a test play their periods until the test stops them, so their loops wait for no condition.
    PERIODS = MappingProxyType(
        {
            "engine/tests/audio/AudioTapTests.cpp": "The audio thread that stands for the output of a platform plays its periods until the test stops the output.",
            "engine/tests/audio/PulledOutputTests.cpp": "The audio thread that stands for the output of a platform plays its periods until the test stops the output.",
            "engine/tests/runtime/sdl/MouseMotionTests.cpp": "The thread that stands for a mouse sends its motion at the rate of a device until the test stops it.",
            "engine/tests/support/LoopbackServer.cpp": "The thread of the loopback server runs its event loop until the test stops the server.",
        }
    )

    @staticmethod
    def program(path: str) -> str:
        return next(base for base in EngineTestsTest.PROGRAMS if path.startswith(base))

    @staticmethod
    def is_support(path: str) -> bool:
        return path.removeprefix(EngineTestsTest.program(path)).startswith(EngineTestsTest.SUPPORT)

    @staticmethod
    def sources() -> dict[str, str]:
        return {path: text for path, text in EngineSources.read().items() if path.startswith(EngineTestsTest.PROGRAMS)}

    @staticmethod
    def checked_files() -> dict[str, str]:
        return {path: text for path, text in EngineTestsTest.sources().items() if path.endswith(".cpp") and not EngineTestsTest.is_support(path)}

    @staticmethod
    def misplaced(paths: list[str]) -> list[str]:
        found = []
        for path in paths:
            relative = PurePosixPath(path.removeprefix(EngineTestsTest.program(path)))
            mirrored = any((Repository.ROOT / root / relative.parent).is_dir() for root in EngineTestsTest.CODE)
            if not relative.name.endswith("Tests.cpp") or relative.name.endswith("LuaTests.cpp") or not mirrored:
                found.append(path)
        return found

    @staticmethod
    def dimension(path: str) -> str | None:
        relative = path.removeprefix(EngineTestsTest.program(path))
        if relative.startswith(EngineTestsTest.UNDIMENSIONED):
            return None

        return {"2d/": "2D", "3d/": "3D"}.get(relative[:3])

    @staticmethod
    def misnamed(path: str, text: str) -> list[str]:
        found = []
        dimension = EngineTestsTest.dimension(path)
        for suite, test in EngineTestsTest.SUITE.findall(text):
            wrong = (
                not suite.endswith("Test")
                or (path.startswith(EngineTestsTest.LUA_PROGRAM) and "Lua" in suite)
                or (dimension is not None and "2D" not in suite and "3D" not in suite)
                or suite.startswith("DISABLED_")
                or test.startswith("DISABLED_")
            )
            if wrong:
                found.append(f"{path}: {suite}.{test}")
        return found

    @staticmethod
    def count_arguments(text: str) -> int:
        """The count of the arguments of a macro, whose templates and calls hold commas of their own."""
        depth = 0
        count = 1
        for letter in text:
            if letter in "<(":
                depth += 1
            elif letter in ">)":
                depth -= 1
            elif letter == "," and depth == 0:
                count += 1
        return count

    @staticmethod
    def unnamed_types(path: str, text: str) -> list[str]:
        return [
            f"{path}:{text.count('\n', 0, match.start(1)) + 1}"
            for match in EngineTestsTest.TYPED_SUITE.finditer(text)
            if EngineTestsTest.count_arguments(match.group(2)) < EngineTestsTest.TYPED_SUITE_ARGUMENTS[match.group(1)]
        ]

    @staticmethod
    def silent_skips(path: str, text: str) -> list[str]:
        return [f"{path}:{text.count('\n', 0, match.start()) + 1}" for match in EngineTestsTest.SKIP.finditer(text)]

    @staticmethod
    def indent(line: str) -> int:
        return len(line) - len(line.lstrip())

    @staticmethod
    def loop_of(lines: list[str], index: int) -> int | None:
        """The line of the loop that holds the wait of a line, or none when the wait stands outside a loop of its scope."""
        level = EngineTestsTest.indent(lines[index])
        for number in range(index - 1, -1, -1):
            line = lines[number]
            if not line.strip() or EngineTestsTest.indent(line) >= level:
                continue

            level = EngineTestsTest.indent(line)
            if EngineTestsTest.LOOP.match(line):
                return number

            if level == 0 or (EngineTestsTest.SCOPE.search(line) and not EngineTestsTest.CONTROL.match(line)):
                return None
        return None

    @staticmethod
    def unbounded_waits(path: str, text: str) -> list[str]:
        found = []
        lines = text.splitlines()
        for index, line in enumerate(lines):
            if not EngineTestsTest.WAIT.search(line) or line.lstrip().startswith("//"):
                continue

            loop = EngineTestsTest.loop_of(lines, index)
            if loop is None:
                continue

            end = index + 1
            while end < len(lines) and (not lines[end].strip() or EngineTestsTest.indent(lines[end]) > EngineTestsTest.indent(lines[loop])):
                end += 1
            if not EngineTestsTest.BOUND.search("\n".join(lines[loop : end + 1])):
                found.append(f"{path}:{index + 1}")
        return found

    def test_finds_the_wrong_files_and_suites(self):
        assert EngineTestsTest.misplaced(["engine/lua/tests/io/IoTests.cpp"]) == []
        assert EngineTestsTest.misplaced(["engine/lua/tests/core/CoreLuaTests.cpp", "engine/tests/core/Engine.cpp", "engine/tests/cars/CarTests.cpp"]) == [
            "engine/lua/tests/core/CoreLuaTests.cpp",
            "engine/tests/core/Engine.cpp",
            "engine/tests/cars/CarTests.cpp",
        ]
        text = "TEST(BodyTest, Falls) {}\nTEST(Body2DLuaTest, Falls) {}\nTEST_F(Body2DTest, DISABLED_Falls) {}\nTEST(Body2DChecks, Falls) {}\nTEST(Body2DTest, Falls) {}\n"
        assert EngineTestsTest.misnamed("engine/lua/tests/2d/physics/BodyTests.cpp", text) == [
            "engine/lua/tests/2d/physics/BodyTests.cpp: BodyTest.Falls",
            "engine/lua/tests/2d/physics/BodyTests.cpp: Body2DLuaTest.Falls",
            "engine/lua/tests/2d/physics/BodyTests.cpp: Body2DTest.DISABLED_Falls",
            "engine/lua/tests/2d/physics/BodyTests.cpp: Body2DChecks.Falls",
        ]
        assert EngineTestsTest.misnamed("engine/tests/2d/tiled/MapTests.cpp", "TEST(MapTest, Reads) {}\n") == []

    def test_finds_skips_without_a_sentence(self):
        text = 'if (none) {\n    GTEST_SKIP();\n}\nif (other) {\n    GTEST_SKIP() << "The device draws no lines.";\n}\n'
        assert EngineTestsTest.silent_skips("engine/tests/gpu/DrawTests.cpp", text) == ["engine/tests/gpu/DrawTests.cpp:2"]

    def test_finds_typed_suites_whose_types_have_no_name(self):
        text = (
            "TYPED_TEST_SUITE(TreeTest, Trees);\n"
            "TYPED_TEST_SUITE(TreeTest, ::testing::Types<QuadTree, HashGrid<int>>);\n"
            "TYPED_TEST_SUITE(TreeTest, Trees, TreeTest<QuadTree>::Names);\n"
            "INSTANTIATE_TYPED_TEST_SUITE_P(Every, TreeTest, Trees);\n"
            "INSTANTIATE_TYPED_TEST_SUITE_P(Every, TreeTest, Trees, TreeNames);\n"
        )
        assert EngineTestsTest.unnamed_types("engine/tests/2d/spatial/TreeTests.cpp", text) == [
            "engine/tests/2d/spatial/TreeTests.cpp:1",
            "engine/tests/2d/spatial/TreeTests.cpp:2",
            "engine/tests/2d/spatial/TreeTests.cpp:4",
        ]

    def test_finds_loops_that_wait_without_a_bound(self):
        text = (
            "void pump() {\n"
            "    while (!ready) {\n"
            "        std::this_thread::sleep_for(kStep);\n"
            "    }\n"
            "    const auto deadline = std::chrono::steady_clock::now() + kBound;\n"
            "    while (!ready && std::chrono::steady_clock::now() < deadline) {\n"
            "        std::this_thread::yield();\n"
            "    }\n"
            "    for (int frame = 0; frame < kFrames && !ready; ++frame) {\n"
            "        test::EventLoop::yield();\n"
            "    }\n"
            "    while (true) {\n"
            "        if (ready) {\n"
            "            break;\n"
            "        }\n"
            "        if (late) {\n"
            "            std::this_thread::sleep_for(kStep);\n"
            "        }\n"
            "    }\n"
            "    std::this_thread::sleep_for(kQuiet);\n"
            "}\n"
        )
        assert EngineTestsTest.unbounded_waits("engine/tests/core/PumpTests.cpp", text) == ["engine/tests/core/PumpTests.cpp:3", "engine/tests/core/PumpTests.cpp:17"]

    def test_every_test_file_sits_in_the_folder_of_its_code_with_one_name(self):
        misplaced = EngineTestsTest.misplaced(sorted(EngineTestsTest.checked_files()))
        assert misplaced == [], (
            f'These test files sit outside the folder of the code they test or take another name than "<Subject>Tests.cpp". Move each one to the folder of its code and name it after its subject: {misplaced}.'
        )

    def test_every_suite_takes_its_subject_and_no_test_is_disabled(self):
        misnamed = [name for path, text in EngineTestsTest.checked_files().items() for name in EngineTestsTest.misnamed(path, text)]
        assert misnamed == [], (
            f'These suites lack the suffix "Test", repeat "Lua" in the program that only runs Lua, lack the dimension of their folder, or are disabled. Name each suite after its subject and run every test: {sorted(misnamed)}.'
        )

    def test_every_skip_says_what_the_platform_lacks(self):
        skips = [place for path, text in EngineTestsTest.checked_files().items() for place in EngineTestsTest.silent_skips(path, text)]
        assert skips == [], f'These tests skip without a sentence. Stream the sentence that says what the platform or the hardware lacks after "GTEST_SKIP()": {sorted(skips)}.'

    def test_every_typed_suite_names_its_types(self):
        unnamed = [place for path, text in EngineTestsTest.checked_files().items() for place in EngineTestsTest.unnamed_types(path, text)]
        assert unnamed == [], (
            f'These suites run for several types that their results only number, so nobody reads which type failed. Give each one a class whose "GetName" names every type as the last argument of its macro: {sorted(unnamed)}.'
        )

    def test_every_loop_that_waits_by_time_has_a_bound(self):
        waits = [place for path, text in EngineTestsTest.sources().items() if path not in EngineTestsTest.PERIODS for place in EngineTestsTest.unbounded_waits(path, text)]
        assert waits == [], f"These loops of the engine tests wait by time without a deadline or a count. Bound each one and fail the test when the bound runs out: {sorted(waits)}."

    def test_every_listed_period_still_waits_without_a_bound(self):
        stale = sorted(path for path in EngineTestsTest.PERIODS if not EngineTestsTest.unbounded_waits(path, EngineTestsTest.sources().get(path, "")))
        assert stale == [], f"These files of the list of periods no longer hold a loop that waits without a bound. Take them out of the list: {stale}."
