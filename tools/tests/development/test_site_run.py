import http.client
import json
import re
import threading
import urllib.request

from haylen.development.development_server import DevelopmentServer
from haylen.development.site_run import SiteRun
from haylen.development.site_server import SiteServer
from haylen.development.web_handler import WebHandler
from tests.development.development_fixture import DevelopmentFixture


class SiteRunTest:
    @staticmethod
    def follow_build(port: int, build: str) -> tuple[http.client.HTTPConnection, http.client.HTTPResponse]:
        """Opens the stream of the build of the site as the page of a build does."""
        connection = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
        connection.request("GET", f"{WebHandler.BUILD_EVENTS}?build={build}")
        return connection, connection.getresponse()

    def test_only_development_runs_tell_the_page_to_connect(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        site = tmp_path / "site"
        site.mkdir()
        fixture.layout.zip(site / SiteRun.ARCHIVE)
        (site / SiteRun.CONFIG).write_text(json.dumps({"name": "App"}), encoding="utf-8")
        fixture.add_environment({"KIT_KEY": "abc"})

        with SiteRun(fixture.context, fixture.product("Release"), DevelopmentFixture.launch(development=False), site) as run:
            assert run.development is None
            assert [name for name, _ in run.rows()] == ["App", "Page", "Site"]
        assert "development" not in json.loads((site / SiteRun.CONFIG).read_text(encoding="utf-8"))

        with SiteRun(fixture.context, fixture.product(), DevelopmentFixture.launch(development=True), site) as run:
            serving = threading.Thread(target=run.server.serve)
            serving.start()
            with urllib.request.urlopen(f"{run.server.url}{SiteRun.CONFIG}", timeout=10) as served:
                answered = json.loads(served.read())
            run.server.shutdown()
            serving.join(timeout=10)
            development = {"path": DevelopmentServer.PATH, "token": run.development.token, "environment": {"KIT_KEY": "abc"}, "build": SiteServer.build(site), "buildEvents": WebHandler.BUILD_EVENTS}
            assert answered == {"name": "App", "development": development}
            assert json.loads((site / SiteRun.CONFIG).read_text(encoding="utf-8")) == {"name": "App"}
            assert re.fullmatch("[0-9a-f]{12}", run.development.token)
            assert run.development.manifest == fixture.manifest
            assert [name for name, _ in run.rows()] == ["App", "Page", "Site", "Hot reload", "Debugger"]

    def test_a_page_of_an_earlier_build_loads_again_once_the_site_built_again(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        site = tmp_path / "site"
        site.mkdir()
        fixture.layout.zip(site / SiteRun.ARCHIVE)
        (site / SiteRun.CONFIG).write_text(json.dumps({"name": "App"}), encoding="utf-8")
        (site / "haylen.wasm").write_bytes(b"first")
        launch = DevelopmentFixture.launch(development=True, port=DevelopmentFixture.free_port())

        with SiteRun(fixture.context, fixture.product(), launch, site) as run:
            serving = threading.Thread(target=run.server.serve)
            serving.start()
            first = SiteServer.build(site)
            connection, current = SiteRunTest.follow_build(run.server.port, first)
            assert current.getheader("Content-Type") == "text/event-stream"
            assert current.readline() == f"retry: {WebHandler.BUILD_RETRY_MILLISECONDS}\n".encode()
            run.server.shutdown()
            serving.join(timeout=10)
        # The page of this build keeps its stream until the run ends.
        assert current.read() == b"\n"
        connection.close()

        # A native part changed, so the run builds the site again and serves it on the same port.
        (site / "haylen.wasm").write_bytes(b"second")
        with SiteRun(fixture.context, fixture.product(), launch, site) as run:
            serving = threading.Thread(target=run.server.serve)
            serving.start()
            second = SiteServer.build(site)
            connection, earlier = SiteRunTest.follow_build(run.server.port, first)
            assert earlier.read() == f"event: reload\ndata: {second}\n\n".encode()
            connection.close()
            run.server.shutdown()
            serving.join(timeout=10)
        assert second != first
        assert "An open page loads the new build of the site." in fixture.output.getvalue()
