import sys
from pathlib import Path

from haylen.core.host import Host
from haylen.model.core_contributions import CoreContributions
from tests.support.tooling_fixture import ToolingFixture


class FakeExtension:
    """Adds a plugin with a tool extension to an app of the tests, whose prebuilt executable for this machine is a script of the tests that the Python of the tests runs, so a test drives every kind of task without uv or a network."""

    @staticmethod
    def host() -> str:
        return next(name for name, machine in CoreContributions.HOSTS.items() if machine == (Host.system(), Host.architecture()))

    @staticmethod
    def add(fixture: ToolingFixture, app: Path, identifier: str, fields: dict, script: str, parameters: dict | None = None, contributions: list[dict] | None = None) -> Path:
        """Writes the plugin `identifier` with one tool extension of the fields, named after the plugin, its other contributions and the script that answers its tasks."""
        contribution = {"type": "toolExtension", "platforms": ["fake"], "name": identifier, "executables": {FakeExtension.host(): "tooling/extension"}, **fields}
        plugin = fixture.plugin(app, identifier, {"parameters": parameters or {}, "contributions": [contribution, *(contributions or [])]})
        executable = plugin / "tooling" / "extension"
        executable.parent.mkdir()
        executable.write_text(f"#!{sys.executable}\n{script}", encoding="utf-8")
        executable.chmod(0o755)
        return plugin
