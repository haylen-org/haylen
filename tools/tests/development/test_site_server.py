import http.client
import re
import socket
import threading

import pytest

from haylen.cli.application import Application
from haylen.cli.command_session import CommandSession
from haylen.core.errors.development_error import DevelopmentError
from haylen.development.site_server import SiteServer
from tests.support.tooling_fixture import ToolingFixture


class SiteServerTest:
    """The server of web sites serves the shards of a protected release by byte range with a strong validator, as a content delivery network does, and every connection that a page opens at once."""

    @pytest.fixture
    def site(self, tmp_path):
        (tmp_path / "app").mkdir()
        (tmp_path / "app" / "shard.hpak").write_bytes(bytes(range(256)) * 4)
        server = SiteServer(tmp_path, "127.0.0.1", 0)
        threading.Thread(target=server.serve, daemon=True).start()
        yield server
        server.shutdown()
        server.close()

    @staticmethod
    def get(server: SiteServer, headers: dict[str, str]) -> tuple[http.client.HTTPResponse, bytes]:
        connection = http.client.HTTPConnection("127.0.0.1", server.port, timeout=5)
        connection.request("GET", "/app/shard.hpak", headers=headers)
        response = connection.getresponse()
        body = response.read()
        connection.close()
        return response, body

    def test_serves_every_connection_that_a_page_opens_while_the_server_is_busy(self, tmp_path):
        (tmp_path / "app.zip").write_bytes(b"z" * 200_000)
        server = SiteServer(tmp_path, "127.0.0.1", 0)

        # The page opens its connections while the server is too busy to accept them, as on a machine under load, and the listen queue holds every one until the server takes it.
        statuses = []
        connections = []
        for _ in range(48):
            try:
                connection = socket.create_connection(("127.0.0.1", server.port), timeout=10)
                connection.sendall(b"GET /app.zip HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n")
                connections.append(connection)
            except OSError as error:
                statuses.append(type(error).__name__.encode())
        threading.Thread(target=server.serve, daemon=True).start()

        try:
            for connection in connections:
                try:
                    response = b""
                    while chunk := connection.recv(1 << 16):
                        response += chunk
                    statuses.append(response.split(b"\r\n", 1)[0] if len(response) > 200_000 else b"short")
                except OSError as error:
                    statuses.append(type(error).__name__.encode())
                connection.close()
        finally:
            server.shutdown()
            server.close()
        assert statuses == [b"HTTP/1.0 200 OK"] * 48

    def test_serves_ranges_and_the_whole_file_when_the_file_changed(self, site):
        whole, body = SiteServerTest.get(site, {})
        assert whole.status == 200
        assert len(body) == 1024
        validator = whole.getheader("ETag")
        assert re.fullmatch('"400-[0-9a-f]+"', validator)

        part, body = SiteServerTest.get(site, {"Range": "bytes=10-19"})
        assert part.status == 206
        assert part.getheader("Content-Range") == "bytes 10-19/1024"
        assert body == bytes(range(10, 20))

        resumed, body = SiteServerTest.get(site, {"Range": "bytes=1000-", "If-Range": validator})
        assert (resumed.status, len(body)) == (206, 24)
        changed, body = SiteServerTest.get(site, {"Range": "bytes=1000-", "If-Range": '"other"'})
        assert (changed.status, len(body)) == (200, 1024)
        beyond, _ = SiteServerTest.get(site, {"Range": "bytes=5000-"})
        assert beyond.status == 416

    @pytest.mark.parametrize(("host", "shown"), [("0.0.0.0", "127.0.0.1"), ("127.0.0.1", "127.0.0.1"), ("::1", "[::1]")])
    def test_the_address_of_the_site_opens_in_a_browser_of_this_machine(self, tmp_path, host, shown):
        server = SiteServer(tmp_path, host, 0)
        assert server.url == f"http://{shown}:{server.port}/"
        server.close()

    def test_a_page_that_reloads_while_it_downloads_prints_no_failure(self, tmp_path, monkeypatch, capfd):
        (tmp_path / "haylen.wasm").write_bytes(bytes(16 * 1024 * 1024))
        server = SiteServer(tmp_path, "127.0.0.1", 0)
        answered = threading.Event()
        monkeypatch.setattr(server.server, "shutdown_request", lambda request: (request.close(), answered.set()))
        threading.Thread(target=server.serve, daemon=True).start()

        try:
            connection = socket.create_connection(("127.0.0.1", server.port), timeout=10)
            connection.sendall(b"GET /haylen.wasm HTTP/1.1\r\nHost: localhost\r\n\r\n")
            assert connection.recv(16)
            # A connection that closes with bytes it never read resets.
            connection.close()
            assert answered.wait(10)
        finally:
            server.shutdown()
            server.close()
        assert capfd.readouterr().err == ""

    def test_sends_no_isolation_policy_that_blocks_the_scripts_of_plugins(self, site):
        response, _ = SiteServerTest.get(site, {})
        assert response.getheader("Cross-Origin-Embedder-Policy") is None
        assert response.getheader("Cross-Origin-Opener-Policy") is None

        parser, _ = Application.parser()
        assert parser.parse_args(["serve", "site"]).coep == "off"

    def test_a_site_sends_the_headers_of_its_policy_and_refuses_isolation_options(self, tmp_path):
        (tmp_path / "app").mkdir()
        (tmp_path / "app" / "shard.hpak").write_bytes(b"s")
        (tmp_path / "headers.json").write_text('{"headers": {"Content-Security-Policy": "default-src \'self\'", "Cross-Origin-Opener-Policy": "same-origin"}}', encoding="utf-8")
        server = SiteServer(tmp_path, "127.0.0.1", 0)
        threading.Thread(target=server.serve, daemon=True).start()
        try:
            response, _ = SiteServerTest.get(server, {})
            assert response.getheader("Content-Security-Policy") == "default-src 'self'"
            assert response.getheader("Cross-Origin-Opener-Policy") == "same-origin"
        finally:
            server.shutdown()
            server.close()

        with pytest.raises(DevelopmentError, match='Leave out "--coep" and "--coop"'):
            SiteServer(tmp_path, "127.0.0.1", 0, coop="same-origin")

    @staticmethod
    def serve_once(server: SiteServer) -> None:
        """Answers one request of the page in place of serving until Ctrl+C."""
        request = threading.Thread(target=SiteServerTest.get, args=(server, {}))
        request.start()
        server.server.handle_request()
        request.join(timeout=5)

    def test_the_command_serves_the_current_folder_when_it_names_no_folder(self, tmp_path, monkeypatch):
        site = tmp_path / "site"
        site.mkdir()
        (site / "index.html").write_text("<!doctype html>", encoding="utf-8")
        monkeypatch.chdir(site)
        monkeypatch.setattr(SiteServer, "serve", SiteServerTest.serve_once)

        parser, commands = Application.parser()
        arguments = parser.parse_args(["serve", "--port", "0"])
        result = commands[arguments.command_path].run(arguments, CommandSession(ToolingFixture(tmp_path).context, False))
        assert result["folder"] == str(site.resolve())

    def test_a_port_that_something_else_uses_fails_with_what_to_do(self, site, tmp_path):
        with pytest.raises(DevelopmentError, match='pick another one with "--port"'):
            SiteServer(tmp_path, "127.0.0.1", site.port)
