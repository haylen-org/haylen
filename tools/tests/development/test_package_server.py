import functools
import http.client
import threading
from pathlib import Path

import pytest

from haylen.content.model_tool import ModelTool
from haylen.core.errors.development_error import DevelopmentError
from haylen.development.development_server import DevelopmentServer
from haylen.development.local_server import LocalServer
from haylen.development.package_handler import PackageHandler
from haylen.development.package_server import PackageServer
from tests.content.recording_content_tool import RecordingContentTool
from tests.development.development_fixture import DevelopmentFixture


class PackageServerTest:
    ADDRESS = "ws://192.168.1.20:8000/haylen/development?token=0123456789ab"

    @staticmethod
    def get(server: LocalServer, path: str) -> tuple[http.client.HTTPResponse, bytes]:
        """Asks the server for a path and returns its response with the body it read."""
        connection = http.client.HTTPConnection("127.0.0.1", server.server_address[1], timeout=5)
        connection.request("GET", path)
        response = connection.getresponse()
        body = response.read()
        connection.close()
        return response, body

    def test_the_zip_needs_the_token_and_names_the_development_server(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        archive = tmp_path / "app.zip"
        fixture.layout.zip(archive)
        development = DevelopmentServer(
            fixture.context, fixture.layout, DevelopmentServer.archive_manifest(archive), RecordingContentTool(fixture.context), ModelTool(fixture.context, Path("haylen-model"))
        )
        handler = functools.partial(PackageHandler, development=development, archive=archive, development_address=PackageServerTest.ADDRESS)
        server = LocalServer(("127.0.0.1", 0), handler)
        threading.Thread(target=server.serve_forever, daemon=True).start()

        try:
            response, body = PackageServerTest.get(server, f"/haylen/{development.token}/app.zip")
            assert response.status == 200
            assert body == archive.read_bytes()
            assert response.getheader(PackageHandler.DEVELOPMENT_HEADER) == PackageServerTest.ADDRESS
            assert response.getheader("Access-Control-Expose-Headers") == PackageHandler.DEVELOPMENT_HEADER
            assert PackageServerTest.get(server, "/haylen/0123456789ab/app.zip")[0].status == 403
            assert PackageServerTest.get(server, f"/haylen/app.zip?token={development.token}")[0].status == 404
            assert PackageServerTest.get(server, "/haylen.json")[0].status == 404
        finally:
            server.shutdown()
            server.server_close()
        assert development.manifest == fixture.manifest

    def test_only_the_package_of_a_lua_app_is_served(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        cpp = fixture.tooling.app({"kind": "cpp", "cpp": {"sources": ["src"]}}, "cpp")
        (cpp / "src").mkdir()

        with pytest.raises(DevelopmentError, match=r"is a C\+\+ app, which has no package to serve"):
            PackageServer(fixture.context, cpp, None, "127.0.0.1", 0, RecordingContentTool(fixture.context), ModelTool(fixture.context, Path("haylen-model"))).package()
