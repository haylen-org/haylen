import re
from pathlib import Path

from haylen.core.repository import Repository


class LifetimesTest:
    """Everything that registers ends with its owner through `core::Lifetime`, and work runs one at a time through `core::SerialQueue`, so no class of the engine keeps a flag of its own that tells whether it is still alive, and none builds a queue of work of its own beside a mutex."""

    SOURCE_SUFFIXES = frozenset({".c", ".cpp", ".h", ".hpp", ".mm"})
    FOLDERS = ("src", "include", "lua", "tests", "bench", "tools")
    ALIVE_FLAG = re.compile(r"\b(?:std::)?(?:shared_ptr|weak_ptr|make_shared)\s*<\s*(?:const\s+)?bool\s*>")
    WORK_QUEUE = re.compile(r"\bstd::(?:deque|queue|list)\s*<\s*std::function\s*<")
    MUTEX = re.compile(r"\bstd::(?:mutex|shared_mutex|recursive_mutex)\b")

    # The classes that run work in order beside their lock: the job system with its records and the serial queue itself.
    QUEUE_OWNERS = frozenset({"JobSystem", "ScheduledTask", "SerialQueue", "TaskStore"})

    @staticmethod
    def sources() -> list[Path]:
        """Every C and C++ source of the engine, its tests, benchmarks and tools."""
        found = []
        for folder in LifetimesTest.FOLDERS:
            found.extend(path for path in sorted((Repository.ENGINE / folder).rglob("*")) if path.suffix in LifetimesTest.SOURCE_SUFFIXES)
        return found

    def test_no_class_keeps_an_alive_flag(self):
        found = []
        for path in LifetimesTest.sources():
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
                if LifetimesTest.ALIVE_FLAG.search(line):
                    found.append(f"{path.relative_to(Repository.ROOT).as_posix()}:{number}: {line.strip()}")
        assert found == []

    def test_no_class_builds_a_queue_of_work_beside_a_mutex(self):
        found = []
        for path in LifetimesTest.sources():
            if path.stem in LifetimesTest.QUEUE_OWNERS:
                continue
            text = path.read_text(encoding="utf-8")
            if not LifetimesTest.MUTEX.search(text):
                continue
            for number, line in enumerate(text.splitlines(), start=1):
                if LifetimesTest.WORK_QUEUE.search(line):
                    found.append(f"{path.relative_to(Repository.ROOT).as_posix()}:{number}: {line.strip()}")
        assert found == []
