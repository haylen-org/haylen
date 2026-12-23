import re
import sys
from pathlib import Path

import pytest

from haylen.core.child import Child
from haylen.core.errors.build_error import BuildError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.pipeline.ui_test_server import UiTestServer
from haylen.sdk.host_tools import HostTools
from tests.support.tooling_fixture import ToolingFixture


@pytest.mark.skipif(Host.system() == "windows", reason="Windows starts no script by the interpreter that its first line names, which the server of the tests is.")
class UiTestServerTest:
    """The server of the UI tests of an app plays the package of `ui-tests/server` while the tests run and ends with them, an app without the package has none, and a server that ends too early fails a run that passed and only warns after one that failed."""

    # The program of the server of the tests, which writes its first argument, the package, and then waits to be ended.
    WAITS = "#!{python}\nimport sys, time\nprint(sys.argv[1], flush=True)\ntime.sleep(600)\n"
    ENDS = "#!{python}\nimport sys\nsys.exit(3)\n"
    SECONDS = 20

    @staticmethod
    def server(tooling: ToolingFixture, folder: Path, monkeypatch: pytest.MonkeyPatch, program: str) -> UiTestServer:
        """The server of an app with a package in `ui-tests/server`, which the program plays."""
        executable = folder / "haylen-server"
        executable.write_text(program.format(python=sys.executable), encoding="utf-8")
        executable.chmod(0o755)
        monkeypatch.setattr(HostTools, "locate", lambda context, registry, tool: executable)
        monkeypatch.setattr(Repository, "APPS", folder / "apps")
        app = tooling.app({})
        package = app / "ui-tests" / "server"
        package.mkdir(parents=True)
        (package / "haylen.json").write_text("{}\n", encoding="utf-8")
        return UiTestServer(tooling.context, tooling.registry(), app)

    @staticmethod
    def ended(child: Child | None) -> None:
        assert child is not None
        assert child.wait(UiTestServerTest.SECONDS) == 3

    def test_the_server_plays_the_package_of_the_app_until_the_tests_end(self, tmp_path, monkeypatch):
        tooling = ToolingFixture(tmp_path)
        with UiTestServerTest.server(tooling, tmp_path, monkeypatch, UiTestServerTest.WAITS) as server:
            assert server.child is None
            server.start()
            assert server.log is not None
            deadline = tooling.context.clock.monotonic() + UiTestServerTest.SECONDS
            while server.log.read_text(encoding="utf-8") != f"{server.package}\n":
                assert tooling.context.clock.monotonic() < deadline
                tooling.context.clock.sleep(0.05)
            child = server.child
            assert child is not None
            assert child.poll() is None
        assert child.poll() is not None

    def test_an_app_without_a_package_in_the_folder_has_no_server(self, tmp_path):
        tooling = ToolingFixture(tmp_path)
        with UiTestServer(tooling.context, tooling.registry(), tooling.app({})) as server:
            server.start()
            assert server.child is None

    def test_a_server_that_ends_before_the_tests_fails_a_run_that_passed(self, tmp_path, monkeypatch):
        server = UiTestServerTest.server(ToolingFixture(tmp_path), tmp_path, monkeypatch, UiTestServerTest.ENDS)
        with pytest.raises(BuildError, match=re.escape("The server of the UI tests ended with exit code 3 before the tests did.")), server:
            server.start()
            UiTestServerTest.ended(server.child)

    def test_a_server_that_ends_before_the_tests_only_warns_after_a_run_that_failed(self, tmp_path, monkeypatch):
        tooling = ToolingFixture(tmp_path)
        server = UiTestServerTest.server(tooling, tmp_path, monkeypatch, UiTestServerTest.ENDS)
        with pytest.raises(BuildError, match=re.escape("The UI tests failed.")), server:
            server.start()
            UiTestServerTest.ended(server.child)
            raise BuildError("The UI tests failed.")
        assert "ended with exit code 3 before the tests did" in tooling.output.getvalue()
