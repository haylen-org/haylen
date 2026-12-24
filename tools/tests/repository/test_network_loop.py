import re

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class NetworkLoopTest:
    """The network of the engine runs on the event loop of its job system, so its code starts no thread of its own, and the engine and its tests reach sockets, TLS and HTTP only through Varn and the platform, so no file of the engine names Poco. The one file that does declares the licenses of what Varn links, whose texts every app carries, and it reaches no socket."""

    NETWORK = ("engine/include/haylen/net", "engine/src/net")
    THREADS = re.compile(r"\bstd::(?:j?thread|async)\b|#include <(?:thread|future)>")
    POCO = re.compile(r"\bPoco\b")
    LICENSES = "engine/cmake/haylen-varn-licenses.cmake"

    @staticmethod
    def matches(pattern: re.Pattern[str], *folders: str) -> list[str]:
        """Every line of the text files of the folders that the pattern finds, with its file and line."""
        found = []
        for name in TrackedFiles.names(*folders):
            try:
                text = (Repository.ROOT / name).read_text(encoding="utf-8")
            except UnicodeDecodeError:
                continue
            found += [f"{name}:{number}: {line.strip()}" for number, line in enumerate(text.splitlines(), start=1) if pattern.search(line)]
        return found

    def test_the_network_of_the_engine_starts_no_thread(self):
        assert NetworkLoopTest.matches(NetworkLoopTest.THREADS, *NetworkLoopTest.NETWORK) == []

    def test_no_file_of_the_engine_names_poco(self):
        assert [line for line in NetworkLoopTest.matches(NetworkLoopTest.POCO, "engine") if not line.startswith(f"{NetworkLoopTest.LICENSES}:")] == []
