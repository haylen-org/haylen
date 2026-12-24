import dataclasses
import re
from pathlib import Path

import pytest

from haylen.core.child import Child
from haylen.core.errors.build_error import BuildError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.pipeline.ui_test_server import UiTestServer
from haylen.sdk.host_tools import HostTools
from tests.support.fake_server import FakeServer
from tests.support.manual_clock import ManualClock
from tests.support.tooling_fixture import ToolingFixture


@pytest.mark.skipif(Host.system() == "windows", reason="Windows starts no script by the interpreter that its first line names, which the server of the tests is.")
class UiTestServerTest:
    """The server of the UI tests of an app plays the package of `ui-tests/server` while the tests run and ends with them, an app without the package has none, the tests start once the server takes players, and a server that ends too early fails a run that passed and only warns after one that failed."""

    SECONDS = 20

    @staticmethod
    def server(tooling: ToolingFixture, folder: Path, monkeypatch: pytest.MonkeyPatch, program: Path) -> UiTestServer:
        """The server of an app with a package in `ui-tests/server`, which the program plays."""
        monkeypatch.setattr(HostTools, "locate", lambda context, registry, tool: program)
        monkeypatch.setattr(Repository, "APPS", folder / "apps")
        app = tooling.app({})
        package = app / "ui-tests" / "server"
        package.mkdir(parents=True)
        (package / "haylen.json").write_text("{}\n", encoding="utf-8")
        return UiTestServer(tooling.context, tooling.registry(), app)

    @staticmethod
    def ended(child: Child | None) -> None:
        assert child is not None
        assert child.wait(UiTestServerTest.SECONDS) == FakeServer.STATUS

    def test_the_server_plays_the_package_of_the_app_until_the_tests_end(self, tmp_path, monkeypatch):
        with UiTestServerTest.server(ToolingFixture(tmp_path), tmp_path, monkeypatch, FakeServer.write(tmp_path / "haylen-server")) as server:
            assert server.child is None
            server.start()
            assert server.log is not None
            assert server.log.read_text(encoding="utf-8").startswith(f"{server.package} --data ")
            child = server.child
            assert child is not None
            assert child.poll() is None
        assert child.poll() is not None

    def test_an_app_without_a_package_in_the_folder_has_no_server(self, tmp_path):
        tooling = ToolingFixture(tmp_path)
        with UiTestServer(tooling.context, tooling.registry(), tooling.app({})) as server:
            server.start()
            assert server.child is None

    @pytest.mark.parametrize(
        ("code", "problem"),
        [
            ("import sys; sys.exit(4)", "The server of the UI tests ended with exit code 4 before it was ready for players."),
            ("import time; time.sleep(600)", "The server of the UI tests was not ready for players within 60 seconds."),
        ],
    )
    def test_a_server_that_takes_no_players_fails_before_the_tests_start(self, tmp_path, monkeypatch, code, problem):
        tooling = ToolingFixture(tmp_path)
        server = UiTestServerTest.server(tooling, tmp_path, monkeypatch, FakeServer.write_broken(tmp_path / "haylen-server", code))
        if "sleep" in code:
            server.context = dataclasses.replace(tooling.context, clock=ManualClock())
        with pytest.raises(BuildError, match=re.escape(problem)), server:
            server.start()
        assert server.child is not None
        assert server.child.poll() is not None

    def test_a_server_that_ends_before_the_tests_fails_a_run_that_passed(self, tmp_path, monkeypatch):
        server = UiTestServerTest.server(ToolingFixture(tmp_path), tmp_path, monkeypatch, FakeServer.write(tmp_path / "haylen-server", FakeServer.ENDS))
        with pytest.raises(BuildError, match=re.escape("The server of the UI tests ended with exit code 3 before the tests did.")), server:
            server.start()
            UiTestServerTest.ended(server.child)

    def test_a_server_that_ends_before_the_tests_only_warns_after_a_run_that_failed(self, tmp_path, monkeypatch):
        tooling = ToolingFixture(tmp_path)
        server = UiTestServerTest.server(tooling, tmp_path, monkeypatch, FakeServer.write(tmp_path / "haylen-server", FakeServer.ENDS))
        with pytest.raises(BuildError, match=re.escape("The UI tests failed.")), server:
            server.start()
            UiTestServerTest.ended(server.child)
            raise BuildError("The UI tests failed.")
        assert "ended with exit code 3 before the tests did" in tooling.output.getvalue()
