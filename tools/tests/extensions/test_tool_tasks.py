import dataclasses
import json
import re
from collections.abc import Mapping
from pathlib import Path

import pytest

from haylen.contract.tool_protocol import ToolProtocol
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.host import Host
from haylen.core.process import Process
from haylen.extensions.tool_extension import ToolExtension
from haylen.extensions.tool_tasks import ToolTasks
from haylen.model.configuration import Configuration
from haylen.model.resolved_product import ResolvedProduct
from tests.support.fake_extension import FakeExtension
from tests.support.manual_clock import ManualClock
from tests.support.tooling_fixture import ToolingFixture


@pytest.mark.skipif(Host.system() == "windows", reason="Windows starts no script by the interpreter that its first line names, which the extension of the tests is.")
class ToolTasksTest:
    """The tasks of a tool extension through the protocol: the start with the values and secrets of the plugin, the log and the result that pass its schemas, a failure, a line that is no message, a failure after the result, an extension that ends without an answer or passes its bound, and a secret that the terminal and the log of the command show masked."""

    SECRET = "s3cr3t-value"
    # The extension of the tests, which answers by the first argument of its command.
    SCRIPT = """
import json, os, subprocess, sys, time
start = json.loads(sys.stdin.readline())
mode = start["request"]["arguments"][0]
if mode == "ok":
    print(json.dumps({"message": "log", "level": "info", "text": "Tiles of " + start["plugin"]["id"] + "."}), flush=True)
    print(json.dumps({"message": "progress", "fraction": 0.5}), flush=True)
    print(json.dumps({"message": "result", "result": {"start": start, "backwards": start["secrets"]["token"][::-1]}}), flush=True)
elif mode == "secret":
    sys.stderr.write("The token " + start["secrets"]["token"] + " opened the store.\\n")
    print(json.dumps({"message": "log", "level": "warning", "text": "The token is " + start["secrets"]["token"] + "."}), flush=True)
    print(json.dumps({"message": "result", "result": {}}), flush=True)
elif mode == "fail":
    print(json.dumps({"message": "failure", "text": "The tiles are damaged."}), flush=True)
elif mode == "garbage":
    print("hello", flush=True)
elif mode == "unknown":
    print(json.dumps({"message": "start"}), flush=True)
elif mode == "list":
    print(json.dumps({"message": ["log"]}), flush=True)
elif mode == "constant":
    print('{"message": "progress", "fraction": NaN}', flush=True)
elif mode == "late":
    print(json.dumps({"message": "result", "result": {}}), flush=True)
    sys.exit(4)
elif mode == "signal":
    os.kill(os.getpid(), 9)
elif mode == "child":
    subprocess.run([sys.executable, "-c", "import time; time.sleep(60)"])
else:
    sys.exit(3)
"""

    def extension(self, tmp_path: Path, environment: dict[str, str], bound: dict[str, int] | None = None) -> tuple[ToolingFixture, ToolExtension, ResolvedProduct]:
        """The extension of the tests with the normal bound of the tasks, or with the bound of `bound` on a clock that only the bound moves, so no case waits for real time."""
        fixture = ToolingFixture(tmp_path)
        fixture.context = dataclasses.replace(fixture.context, environment=environment)
        if bound is not None:
            clock = ManualClock()
            fixture.context = dataclasses.replace(fixture.context, process=Process(fixture.context.terminal, clock), clock=clock)
        fixture.sdk()
        app = fixture.app({"plugins": {"tiles": {"parameters": {"style": "dark"}}}})
        parameters = {
            "style": {"type": "string", "description": "The style."},
            "token": {"type": "string", "description": "The token of the store.", "secret": True, "default": "$ENV{TILES_TOKEN}", "required": True},
        }
        FakeExtension.add(fixture, app, "tiles", {"kinds": ["command"], "commands": ["tiles"], **(bound or {})}, ToolTasksTest.SCRIPT, parameters)
        product = fixture.resolve(app)
        return fixture, ToolExtension.of(product.primary.plugins, product.primary.contributions, "command")[0], product

    def run(self, fixture: ToolingFixture, extension: ToolExtension, product: ResolvedProduct, mode: str) -> Mapping[str, object]:
        request = {"command": "tiles", "arguments": [mode]}
        return ToolTasks(fixture.context).run(extension, "command", request, app=product.app, target="fake", configuration=Configuration.DEBUG)

    def test_a_task_starts_with_the_values_of_its_plugin_and_ends_with_its_result(self, tmp_path):
        fixture, extension, product = self.extension(tmp_path, {"TILES_TOKEN": ToolTasksTest.SECRET})
        result = self.run(fixture, extension, product, "ok")
        start = result["start"]
        assert result["backwards"] == ToolTasksTest.SECRET[::-1]
        assert ToolProtocol.engine().validator("message", "start").problems(start) == []
        assert (start["kind"], start["name"], start["plugin"]["id"], start["target"], start["configuration"]) == ("command", "tiles", "tiles", "fake", "Debug")
        assert (start["parameters"], start["secrets"], start["request"]["arguments"]) == ({"style": "dark"}, {"token": "******"}, ["ok"])
        assert "Tiles of tiles." in fixture.output.getvalue()

    def test_a_secret_reaches_the_extension_alone(self, tmp_path):
        fixture, extension, product = self.extension(tmp_path, {"TILES_TOKEN": ToolTasksTest.SECRET})
        self.run(fixture, extension, product, "secret")
        log = (tmp_path / "logs" / "test.log").read_text(encoding="utf-8")
        assert ToolTasksTest.SECRET not in fixture.output.getvalue() + log
        assert "The token is ******." in fixture.output.getvalue()
        assert "The token ****** opened the store." in log
        assert ToolTasksTest.SECRET not in json.dumps(product.describe())

    def test_a_secret_of_several_lines_shows_none_of_them(self, tmp_path):
        key = "-----BEGIN KEY-----\nMIIEvQIBADANBg\n-----END KEY-----"
        fixture, extension, product = self.extension(tmp_path, {"TILES_TOKEN": key})
        self.run(fixture, extension, product, "secret")
        assert "MIIEvQIBADANBg" not in fixture.output.getvalue() + (tmp_path / "logs" / "test.log").read_text(encoding="utf-8")

    @pytest.mark.parametrize(
        ("mode", "message"),
        [
            ("fail", 'The tool extension "tiles" of the plugin "tiles" failed: The tiles are damaged.'),
            ("garbage", "wrote a line that is no JSON object of the protocol of tool extensions."),
            ("unknown", 'wrote a line that is no message of an extension, such as "log" or "result".'),
            ("list", 'wrote a line that is no message of an extension, such as "log" or "result".'),
            ("constant", 'The key "fraction" must be a number.'),
            ("late", "wrote its result and then ended with exit code 4, so the task may not be done."),
            ("signal", "was stopped by the signal 9 before it wrote a result or a failure."),
            ("exit", "ended with exit code 3 before it wrote a result or a failure."),
        ],
    )
    def test_a_task_that_ends_without_a_result_fails_with_why(self, tmp_path, mode: str, message: str):
        fixture, extension, product = self.extension(tmp_path, {"TILES_TOKEN": ToolTasksTest.SECRET})
        with pytest.raises(BuildError, match=re.escape(message)):
            self.run(fixture, extension, product, mode)

    # The extension waits for a program of its own, which holds its output open, as the Python that uv runs does.
    def test_a_task_that_passes_its_bound_is_stopped_with_what_it_started(self, tmp_path):
        fixture, extension, product = self.extension(tmp_path, {"TILES_TOKEN": ToolTasksTest.SECRET}, {"seconds": 1})
        with pytest.raises(BuildError, match=re.escape('The tool extension "tiles" of the plugin "tiles" did not end within 1 seconds, so it was stopped.')):
            self.run(fixture, extension, product, "child")

    def test_a_required_secret_that_the_environment_lacks_fails_before_the_task(self, tmp_path):
        fixture, extension, product = self.extension(tmp_path, {})
        with pytest.raises(InvalidManifestError, match=re.escape('the environment variable "TILES_TOKEN", which is not set.')):
            self.run(fixture, extension, product, "ok")
