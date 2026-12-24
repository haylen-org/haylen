import re
import socket
import sys
import threading
from pathlib import Path
from types import SimpleNamespace

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.development.development_reach import DevelopmentReach
from haylen.development.run_server import RunServer
from haylen.development.running_app import RunningApp
from haylen.model.launch_request import LaunchRequest
from haylen.model.verification_report import VerificationReport
from tests.development.development_fixture import DevelopmentFixture
from tests.support.fake_server import FakeServer


class RunServerTest:
    """The dedicated server that `haylen app run --with-server` plays beside an app: it reads its port from `--port`, its lines carry a mark, it ends with the app, and one that fails first stops the app with its last lines."""

    class Pipeline:
        """The pipeline of the server of an app, whose build is there already and whose run starts a program as the backend of the server does."""

        def __init__(self, fixture: DevelopmentFixture, program: Path) -> None:
            self.fixture = fixture
            self.context = fixture.context
            self.product = fixture.product()
            self.program = program

        def run_request(self, request, device):
            return request

        def resolve(self, request, build_sdk):
            return self.product.prepared.product

        def require(self, resolved, operation):
            return None

        def prepare(self, resolved):
            return resolved

        def build(self, prepared):
            return self.product

        def verify(self, product):
            return VerificationReport(checks=())

        def run(self, product, launch):
            with RunningApp(self.context, product, launch, DevelopmentReach.LOOPBACK, self.fixture.folder) as run:
                run.show("This machine, as a dedicated server")
                run.follow([sys.executable, self.program, *launch.options[LaunchRequest.SERVER_OPTIONS], *run.launch_arguments])

    @staticmethod
    def server(tmp_path: Path, monkeypatch: pytest.MonkeyPatch, serving: str) -> tuple[RunServer, DevelopmentFixture]:
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        pipeline = RunServerTest.Pipeline(fixture, FakeServer.write(tmp_path / "server.py", serving))
        server = RunServer(pipeline, pipeline.product.prepared.product.request, 7400, 0, ("--level", "3"))
        assert server.builds.request.target == RunServer.TARGET
        server.build()
        return server, fixture

    def test_the_server_reads_its_port_marks_its_lines_and_ends_with_the_app(self, tmp_path, monkeypatch):
        server, fixture = RunServerTest.server(tmp_path, monkeypatch, FakeServer.PLAYS)
        with server:
            server.play()
            assert server.ended() is None
            assert re.search(r"^\[server\] --health-host 127\.0\.0\.1 --health-port \d+ -- --port 7400 --level 3$", fixture.output.getvalue(), re.MULTILINE)
        assert server.ended() == "by itself"
        assert server.failure == ""
        assert "Keys" not in fixture.output.getvalue(), "The keys of the terminal belong to the app."

    def test_a_server_that_fails_first_stops_the_app_and_the_run_with_its_last_lines(self, tmp_path, monkeypatch):
        server, _ = RunServerTest.server(tmp_path, monkeypatch, FakeServer.ENDS)
        stop = threading.Event()
        watch = SimpleNamespace(follow=lambda stop, stopped: None)
        with pytest.raises(BuildError, match=re.escape("The server ended with an error before the app did.")) as failure, server:
            server.play()
            server.follow_app(watch, stop.set, threading.Event())
            assert stop.wait(DevelopmentFixture.WAIT_SECONDS)
        assert FakeServer.LAST_WORDS in failure.value.details

    def test_a_port_that_something_else_uses_fails_with_the_option_that_picks_another(self):
        for kind in (socket.SOCK_STREAM, socket.SOCK_DGRAM):
            with socket.socket(type=kind) as taken:
                taken.bind(("0.0.0.0", 0))
                if kind == socket.SOCK_STREAM:
                    taken.listen()
                port = taken.getsockname()[1]
                with pytest.raises(InvalidOptionError, match=rf'cannot listen on port {port}, .* pick another port with "--server-port"\.'):
                    RunServer.check_port(port)
        with pytest.raises(InvalidOptionError, match=re.escape('"--server-port" takes a port from 1 to 65535, not 70000')):
            RunServer.check_port(70000)
        RunServer.check_port(DevelopmentFixture.free_port())

    def test_the_app_stops_at_once_when_the_server_ended_before_it_started(self, tmp_path, monkeypatch):
        server, _ = RunServerTest.server(tmp_path, monkeypatch, FakeServer.ENDS)
        server.play()
        DevelopmentFixture.wait(lambda: server.ended() is not None)
        stop = threading.Event()
        server.follow_app(SimpleNamespace(follow=lambda stop, stopped: None), stop.set, threading.Event())
        assert stop.is_set()
