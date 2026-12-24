import contextlib
import functools
import hashlib
import json
from collections.abc import Mapping
from pathlib import Path

from haylen.core.errors.development_error import DevelopmentError
from haylen.development.development_address import DevelopmentAddress
from haylen.development.development_server import DevelopmentServer
from haylen.development.local_server import LocalServer
from haylen.development.web_handler import WebHandler
from haylen.model.launch_request import LaunchRequest
from haylen.model.web_site_files import WebSiteFiles


class SiteServer:
    """Serves a folder of this machine as a web site with the headers that WebAssembly pages need, through `WebHandler`, and with a development server on the same port when a run plays the site in development. The site of an app names the headers of its policy in `headers.json`, which the server sends with every file, and a folder without one takes the isolation policies that the options name, where "off" sends no header. In development, the server names the build of the site by a digest of its files, which the pages of the run follow, so a page of an earlier build of the run loads again once the site built again. It listens as soon as it is made, so a port that something else uses fails before anything else starts."""

    NO_POLICY = "off"

    def __init__(self, folder: Path, host: str, port: int, coep: str = NO_POLICY, coop: str = NO_POLICY, development: DevelopmentServer | None = None, handler: type[WebHandler] = WebHandler) -> None:
        self.folder = folder
        self.host = host
        build = SiteServer.build(folder) if development is not None else ""
        answering = functools.partial(handler, directory=str(folder), headers=SiteServer.headers(folder, coep, coop), development=development, build=build)
        try:
            self.server = LocalServer((host, port), answering)
        except OSError as error:
            raise DevelopmentError(f'The web server cannot listen on port {port} of "{host}": {error.strerror}. Stop what uses the port, or pick another one with "--port".') from error

    @staticmethod
    def headers(folder: Path, coep: str, coop: str) -> Mapping[str, str]:
        """The headers of the policy of the site, from its `headers.json` or else from the isolation policies of the options."""
        path = folder / WebSiteFiles.HEADERS
        if not path.is_file():
            policies = {"Cross-Origin-Embedder-Policy": coep, "Cross-Origin-Opener-Policy": coop}
            return {name: value for name, value in policies.items() if value != SiteServer.NO_POLICY}
        if (coep, coop) != (SiteServer.NO_POLICY, SiteServer.NO_POLICY):
            raise DevelopmentError(f'The site in `{folder}` names its headers in "{WebSiteFiles.HEADERS}", which the plugins and "haylen.json" of its app decide. Leave out "--coep" and "--coop".')
        try:
            headers = json.loads(path.read_text(encoding="utf-8"))["headers"]
        except (ValueError, KeyError, TypeError) as error:
            raise DevelopmentError(f'The file `{path}` is damaged. Build the app again with "haylen app build --target web".') from error
        return {str(name): str(value) for name, value in headers.items()}

    @staticmethod
    def build(folder: Path) -> str:
        """Hashes the name, the size and the time of the last change of every file of the site, which changes when a build writes a file of the site again."""
        hashed = hashlib.sha256()
        for path in sorted(folder.rglob("*")):
            if path.is_file():
                status = path.stat()
                hashed.update(f"{path.relative_to(folder).as_posix()}\0{status.st_size}\0{status.st_mtime_ns}\0".encode())
        return hashed.hexdigest()

    def __enter__(self) -> SiteServer:
        return self

    def __exit__(self, *_: object) -> None:
        self.close()

    @property
    def port(self) -> int:
        return self.server.server_address[1]

    @property
    def url(self) -> str:
        """The address at which this machine opens the site. A server that listens on every address opens at the loopback address, which browsers trust, since a page at `0.0.0.0` gets no WebGPU and no sound."""
        host = DevelopmentAddress.LOOPBACK if self.host == DevelopmentAddress.EVERY_ADDRESS else self.host
        return f"http://{LaunchRequest.authority(host, self.port)}/"

    def serve(self) -> None:
        """Serves until Ctrl+C or a call of `shutdown` from another thread stops the server."""
        with contextlib.suppress(KeyboardInterrupt):
            self.server.serve_forever()

    def shutdown(self) -> None:
        self.server.shutdown()

    def close(self) -> None:
        self.server.server_close()
