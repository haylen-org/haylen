import re

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class NetworkLoopTest:
    """The network of the engine runs on the event loop of its job system, so its code starts no thread of its own, and the engine and its tests reach sockets, TLS and HTTP only through Varn and the platform, so no file of the engine names Poco."""

    NETWORK = ("engine/include/haylen/net", "engine/src/net")
    THREADS = re.compile(r"\bstd::(?:j?thread|async)\b|#include <(?:thread|future)>")
    POCO = re.compile(r"\bPoco\b")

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
        assert NetworkLoopTest.matches(NetworkLoopTest.POCO, "engine") == []

    def test_the_scans_find_threads_and_poco(self):
        lines = ("std::thread reader([this] { read(); });", "std::jthread worker;", "auto done = std::async(work);", "#include <thread>", "#include <future>")
        assert [line for line in lines if not NetworkLoopTest.THREADS.search(line)] == []
        assert NetworkLoopTest.POCO.search("#include <Poco/Net/WebSocket.h>") is not None
        assert NetworkLoopTest.POCO.search("Poco::Net::HTTPClientSession session;") is not None
