import json
import socket
from dataclasses import dataclass
from pathlib import Path

from haylen.model.launch_request import LaunchRequest
from haylen.model.product_folders import ProductFolders


@dataclass(frozen=True)
class DevelopmentRecord:
    """The file in the build folder of an app that names the development server of one of its runs with the token of the run, readable by its owner alone, through which `haylen app capture` of another terminal reaches the run. Every run of the app has a record of its own, which its server removes when it closes."""

    FOLDER = "runs"
    LOOPBACK = "127.0.0.1"
    # How long a run on this machine takes to answer that it listens.
    ANSWER_SECONDS = 1

    host: str
    port: int
    token: str

    @property
    def address(self) -> str:
        return f"http://{LaunchRequest.authority(self.host, self.port)}"

    @staticmethod
    def folder(app: Path) -> Path:
        return ProductFolders.app_folder(app) / DevelopmentRecord.FOLDER

    @staticmethod
    def write(app: Path, session: str, host: str, port: int, token: str) -> Path:
        """Writes the record of the server of a session that listens on a host and a port, which this machine reaches at its loopback address when the server listens on every address. A record of the same address belongs to a run that ended without removing it, such as one that the system killed, and goes away."""
        written = DevelopmentRecord(DevelopmentRecord.LOOPBACK if host in ("0.0.0.0", "") else host, port, token)
        for path, record in DevelopmentRecord.read_all(app).items():
            if record.address == written.address:
                path.unlink(missing_ok=True)

        path = DevelopmentRecord.folder(app) / f"{session}.json"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.touch(mode=0o600)
        path.write_text(json.dumps({"host": written.host, "port": port, "token": token}) + "\n", encoding="utf-8")
        return path

    @staticmethod
    def read_all(app: Path) -> dict[Path, DevelopmentRecord]:
        """Reads the records of an app by their files, without one that its run writes or removes right now."""
        records: dict[Path, DevelopmentRecord] = {}
        for path in sorted(DevelopmentRecord.folder(app).glob("*.json")):
            try:
                document = json.loads(path.read_text(encoding="utf-8"))
                records[path] = DevelopmentRecord(document["host"], document["port"], document["token"])
            except FileNotFoundError, json.JSONDecodeError, KeyError, TypeError:
                continue
        return records

    @staticmethod
    def running(app: Path) -> list[DevelopmentRecord]:
        """The records of the runs of an app that still listen, in the order of their ports."""
        return sorted((record for record in DevelopmentRecord.read_all(app).values() if record.listens()), key=lambda record: record.port)

    def listens(self) -> bool:
        try:
            socket.create_connection((self.host, self.port), timeout=DevelopmentRecord.ANSWER_SECONDS).close()
        except OSError:
            return False
        return True
