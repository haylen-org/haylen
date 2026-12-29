import functools
import http
import http.server
import json
import re
import threading
import zipfile
from collections.abc import Callable, Mapping, Sequence
from dataclasses import replace
from pathlib import Path
from types import MappingProxyType, SimpleNamespace
from typing import ClassVar

import pytest

from haylen.cli.application import Application
from haylen.cli.arguments import Arguments
from haylen.cli.command_session import CommandSession
from haylen.cli.commands.content_publish import ContentPublishCommand
from haylen.cli.commands.doctor import DoctorCommand
from haylen.cli.content_arguments import ContentArguments
from haylen.content.content_tool import ContentTool
from haylen.content.model_tool import ModelTool
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.missing_operation_error import MissingOperationError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.development.local_server import LocalServer
from haylen.development.run_builds import RunBuilds
from haylen.development.run_server import RunServer
from haylen.extensions.backend_registry import BackendRegistry
from haylen.extensions.contract import Contract
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.device import Device
from haylen.model.device_group import DeviceGroup
from haylen.model.engine_target import EngineTarget
from haylen.model.environment_report import EnvironmentReport
from haylen.model.launch_request import LaunchRequest
from haylen.model.operation import Operation
from haylen.model.platform_description import PlatformDescription
from haylen.model.port_description import PortDescription
from haylen.model.preparation_state import PreparationState
from haylen.model.product_folders import ProductFolders
from haylen.model.product_request import ProductRequest
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.shader_features import ShaderFeatures
from haylen.model.start_check_request import StartCheckRequest
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.tool_status import ToolStatus
from haylen.model.ui_test_request import UiTestRequest
from haylen.model.verification_report import VerificationReport
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.resolution.plugin_lock import PluginLock
from haylen.toolchains.blender import Blender
from tests.development.development_fixture import DevelopmentFixture
from tests.support.fake_backend import FakeBackend
from tests.support.fake_port import FakePort
from tests.support.host_tools_fixture import HostToolsFixture
from tests.support.tooling_fixture import ToolingFixture


class CommandsTest:
    """The commands run through the parser of the command line against the fake backend, whose SDKs and plugins come from the fixture."""

    class TestingBackend(FakeBackend):
        """The fake backend with the UI tests and the start checks, as a backend from outside the tooling declares them, whose UI tests build for the architecture of their device and whose start check builds for the architectures of the request."""

        def describe(self) -> PlatformDescription:
            description = super().describe()
            return replace(description, operations=description.operations | {Operation.TEST, Operation.CHECK})

        def test(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], object]) -> Mapping[str, object]:
            return {"device": request.device, "classes": list(request.classes), "built": build(("x86_64",))}

        def check(self, request: StartCheckRequest, build: Callable[[tuple[str, ...] | None], object]) -> Mapping[str, object]:
            return {"device": request.device, "graphicsApi": request.graphics_api, "built": build(None)}

    class RunningBackend(FakeBackend):
        """The fake backend that runs apps on devices of one architecture, as Android runs a build for the ABI of the device alone, and keeps what it launched."""

        launched: ClassVar[list[object]] = []
        launches: ClassVar[list[LaunchRequest]] = []
        restarts: ClassVar[int] = 0

        def describe(self) -> PlatformDescription:
            description = super().describe()
            return replace(description, operations=description.operations | {Operation.RUN, Operation.DEVICES})

        def run_architectures(self, target: str, device: str | None) -> tuple[str, ...] | None:
            return ("x86_64",) if device == "phone" else None

        def run(self, product: object, launch: LaunchRequest) -> None:
            CommandsTest.RunningBackend.launched.append(product)
            CommandsTest.RunningBackend.launches.append(launch)
            # A launch stands for one whose native part changed while it played, as often as the test asks.
            if launch.follow_native is not None and CommandsTest.RunningBackend.restarts > 0:
                CommandsTest.RunningBackend.restarts -= 1
                launch.follow_native.__self__.rebuild(threading.Event())

    class ServingBackend(FakeBackend):
        """The backend of the target `server`, whose runs answer their health checks until the command stops them, and which keeps what it launched among the launches of the app."""

        def describe(self) -> PlatformDescription:
            description = super().describe()
            server = FakeBackend.target(RunServer.TARGET, TargetEnvironment.DEVICE, {"arm64": "fake-arm64"}, ("arm64",))
            return replace(
                description, name="serving", targets=(server,), operations=description.operations | {Operation.RUN}, override_sections=MappingProxyType({}), contribution_types=MappingProxyType({})
            )

        def run(self, product: object, launch: LaunchRequest) -> None:
            CommandsTest.RunningBackend.launched.append(product)
            CommandsTest.RunningBackend.launches.append(launch)
            words = launch.options[LaunchRequest.SERVER_OPTIONS]
            health = LocalServer(("127.0.0.1", int(words[words.index("--health-port") + 1])), CommandsTest.HealthHandler)
            stopped = threading.Event()
            launch.follow_native(health.shutdown, stopped)
            health.serve_forever()
            stopped.set()
            health.server_close()
            CommandsTest.RunningBackend.launched.append("The server ended.")

    class HealthHandler(http.server.BaseHTTPRequestHandler):
        """Answers every request as the health checks of a server whose app plays."""

        def do_GET(self) -> None:
            self.send_response(http.HTTPStatus.OK)
            self.end_headers()

        def log_message(self, *_: object) -> None:
            """The requests of the command reach no log."""

    class DeviceBackend(FakeBackend):
        """The fake backend with the devices of several platforms, in the order a backend reports them, and the groups it declares for them."""

        DEVICES = (
            Device(identifier="SIM-OLD", name="iPhone 17", kind="simulator", system="iOS", version="26.0", state="shutdown", targets=("ios-simulator",)),
            Device(identifier="SIM-NEW", name="iPad (A16)", kind="simulator", system="iPadOS", version="27.2", state="booted", targets=("ios-simulator",)),
            Device(identifier="00008110-001428CC0CD0401E", name="My iPhone", kind="device", system="iOS", version="27.2.1", state="disconnected", targets=("ios",)),
            Device(identifier="emulator-5554", name="Pixel_10a", kind="emulator", system="Android", version="17", state="ready", targets=("android",)),
            Device(identifier="CONSOLE", name="Dev kit", kind="device", system="fakeos", version="", state="ready", targets=("fake",)),
        )

        def describe(self) -> PlatformDescription:
            described = super().describe()
            groups = (DeviceGroup(title="Android", systems=("Android",)), DeviceGroup(title="iOS and iPadOS", systems=("iOS", "iPadOS")))
            return replace(described, operations=described.operations | {Operation.DEVICES}, device_groups=groups)

        def devices(self) -> tuple[Device, ...]:
            return CommandsTest.DeviceBackend.DEVICES

    class BuildingPort(FakePort):
        """The fake engine port, which records the SDKs it builds and installs them in the fixture."""

        def __init__(self, context: ToolingContext, fixture: ToolingFixture, requests: list[SdkRequest]) -> None:
            super().__init__(context)
            self.fixture = fixture
            self.requests = requests

        def build_sdk(self, request: SdkRequest) -> SdkManifest:
            self.requests.append(request)
            return self.fixture.sdk(architectures=request.architectures)

    class LackingPort(FakePort):
        """The fake engine port on a machine without its compiler."""

        PROBLEM = 'The command "fakecc" was not found. Install it.'

        def check_environment(self, target: str) -> EnvironmentReport:
            return EnvironmentReport(tools=(ToolStatus(name="fakecc", role=ToolStatus.Role.HOST, version=None, path=None, problem=self.PROBLEM),), problems=())

    class HostBackend(FakeBackend):
        """The fake backend with a target of this machine as well."""

        def describe(self) -> PlatformDescription:
            description = super().describe()
            abis = CommandsTest.host_abis()
            fake = FakeBackend.target("fake-host", TargetEnvironment.HOST, dict(abis), (Host.architecture(),))
            host = replace(fake, target=replace(fake.target, system=Host.system()))
            return replace(description, targets=(*description.targets, host))

    class HostPort(FakePort):
        """An engine port of this machine whose SDK carries the content tool and the model tool, which records the SDKs it builds."""

        def __init__(self, context: ToolingContext, folder: Path, requests: list[SdkRequest]) -> None:
            super().__init__(context)
            self.folder = folder
            self.requests = requests

        def describe(self) -> PortDescription:
            target = Target(name="fake-host-port", system=Host.system(), environment=TargetEnvironment.HOST, architectures=CommandsTest.host_abis(), toolchain="fakecc", minimum_system_version="1.0")
            engine = EngineTarget(target=target, runtime="libfake", graphics_apis=(), shader_languages=(), xr_runtimes=(), capabilities=self.CAPABILITIES)
            return PortDescription(
                name="fake-host", contract=Contract.ENGINE_PORT, version="1.0.0", targets=(engine,), tools=(), host_tools=(ContentTool.TOOL.name, ModelTool.TOOL.name), operations=frozenset()
            )

        def build_sdk(self, request: SdkRequest) -> SdkManifest:
            self.requests.append(request)
            return HostToolsFixture.sdk(self.folder / "sdk" / "host")

    class ShaderTool(ContentTool):
        """A content tool that records its commands and answers the command of the shader packages of 3D with the report of two packages, one of which the app leaves out, writing the kept one into the folder of `--output`."""

        REPORT = MappingProxyType(
            {
                "declared": True,
                "bytes": 420_000,
                "fullBytes": 2_970_000,
                "packages": (
                    {"name": "mesh3d", "keptVariants": 16, "variants": 300, "bytes": 420_000, "fullBytes": 2_870_000},
                    {"name": "occlusion3d", "keptVariants": 0, "variants": 2, "bytes": 0, "fullBytes": 100_000},
                ),
            }
        )

        def __init__(self, context: ToolingContext) -> None:
            super().__init__(context, Path("haylen-content"))
            self.commands: list[list[str]] = []

        def capture(self, arguments: Sequence[object]) -> str:
            command = [str(argument) for argument in arguments]
            self.commands.append(command)
            if "--output" in command:
                folder = Path(command[command.index("--output") + 1]) / "haylen-shaders"
                folder.mkdir(parents=True, exist_ok=True)
                (folder / "mesh3d.shader").write_bytes(b"shader")
            return json.dumps(dict(CommandsTest.ShaderTool.REPORT))

    @staticmethod
    def shader_tool(fixture: ToolingFixture, monkeypatch: pytest.MonkeyPatch) -> CommandsTest.ShaderTool:
        """Makes the pipeline measure and write the shader packages of 3D with a recording tool, into the build folders of apps in the folder of the fixture, and returns it."""
        monkeypatch.setattr(Repository, "APPS", fixture.folder / "apps")
        tool = CommandsTest.ShaderTool(fixture.context)
        monkeypatch.setattr(AppPipeline, "content_tool", lambda pipeline: tool)
        monkeypatch.setattr(AppPipeline, "model_tool", lambda pipeline: ModelTool(fixture.context, Path("haylen-model")))
        return tool

    @staticmethod
    def host_abis() -> MappingProxyType:
        return MappingProxyType({Host.architecture(): "host"})

    @staticmethod
    def resolve(pipeline: AppPipeline, fixture: ToolingFixture, request: ProductRequest, *, build_sdk: bool) -> ResolvedProduct:
        """Resolves a product with the resolver of the fixture, which reads its SDKs and plugins."""
        return fixture.resolver(request.app_folder, pipeline.registry, request.profile).resolve(request)

    @pytest.fixture(autouse=True)
    def own_sdks(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        """Every test reads the SDKs of its own folder, never those that the checkout installed."""
        monkeypatch.setattr(Repository, "SDKS", tmp_path / "sdk")

    @staticmethod
    def session(fixture: ToolingFixture, monkeypatch: pytest.MonkeyPatch, structured: bool = False) -> CommandSession:
        session = CommandSession(fixture.context, structured)
        session.registry = fixture.registry()
        monkeypatch.setattr(AppPipeline, "resolve", functools.partialmethod(CommandsTest.resolve, fixture))
        monkeypatch.setattr(Blender, "find", staticmethod(lambda environment: None))
        return session

    @staticmethod
    def run(session: CommandSession, words: list[str]) -> object:
        parser, commands = Application.parser()
        arguments, command = Application.parse(parser, commands, words)
        return command.run(arguments, session)

    @pytest.mark.parametrize(
        ("words", "work"),
        [
            (["app", "package", "--target", "fake", "--format", "store"], "package apps"),
            (["app", "run", "--target", "fake"], "run apps"),
            (["app", "test", "--target", "fake"], "run UI tests"),
            (["app", "check", "--target", "fake"], "check how apps start"),
        ],
    )
    def test_a_backend_without_the_capability_stops_the_command_before_it_prepares_anything(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, words: list[str], work: str):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({})
        session = CommandsTest.session(fixture, monkeypatch)
        with pytest.raises(MissingOperationError, match=re.escape(f'The target "fake" does not {work}. No installed target does.')):
            CommandsTest.run(session, [*words[:2], str(app), *words[2:]])

    class Built:
        """What the build that a command calls makes in these tests: the request that it resolved, with the architectures it chose, in a product of the app "App"."""

        def __init__(self, path: Path, request: ProductRequest) -> None:
            self.path = path
            self.request = request
            self.prepared = SimpleNamespace(product=SimpleNamespace(app=SimpleNamespace(name="App"), target_name=request.target))

        def describe(self) -> dict:
            return {"architectures": self.request.architectures}

    def test_the_ui_tests_and_the_start_check_are_operations_of_the_backend_which_builds_for_its_device(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        session = CommandsTest.session(fixture, monkeypatch)
        session.registry = fixture.registry([CommandsTest.TestingBackend])
        monkeypatch.setattr(AppPipeline, "resolve", lambda pipeline, request, build_sdk: request)
        monkeypatch.setattr(AppPipeline, "prepare", lambda pipeline, resolved: resolved)
        monkeypatch.setattr(AppPipeline, "build", lambda pipeline, prepared: CommandsTest.Built(tmp_path, prepared))
        monkeypatch.setattr(AppPipeline, "verify", lambda pipeline, product: VerificationReport(checks=()))

        tested = CommandsTest.run(session, ["app", "test", str(app), "--target", "fake", "--device", "phone", "--ui-test", "MenuTests"])
        assert (tested["device"], tested["classes"], tested["built"].request.architectures) == ("phone", ["MenuTests"], ("x86_64",))
        checked = CommandsTest.run(session, ["app", "check", str(app), "--target", "fake", "--architecture", "arm64", "--graphics-api", "webGpu"])
        assert (checked["graphicsApi"], checked["built"].request.architectures) == ("webGpu", ("arm64",))
        with pytest.raises(InvalidOptionError, match=re.escape('so "--device-farm" takes no "--ui-test"')):
            CommandsTest.run(session, ["app", "test", str(app), "--target", "fake", "--device-farm", "Pixel 9", "--ui-test", "MenuTests"])

    def test_a_run_builds_for_the_device_it_plays_on_unless_the_command_names_the_architectures(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        session = CommandsTest.session(fixture, monkeypatch)
        session.registry = fixture.registry([CommandsTest.RunningBackend])
        monkeypatch.setattr(AppPipeline, "resolve", lambda pipeline, request, build_sdk: request)
        monkeypatch.setattr(AppPipeline, "require", lambda pipeline, resolved, operation: None)
        monkeypatch.setattr(RunBuilds, "digest", staticmethod(lambda product: "stamp"))
        monkeypatch.setattr(AppPipeline, "prepare", lambda pipeline, resolved: resolved)
        monkeypatch.setattr(AppPipeline, "build", lambda pipeline, prepared: CommandsTest.Built(tmp_path, prepared))
        monkeypatch.setattr(AppPipeline, "verify", lambda pipeline, product: VerificationReport(checks=()))
        CommandsTest.RunningBackend.launched.clear()

        for words in (["--device", "phone"], ["--device", "tablet"], ["--device", "phone", "--architecture", "arm64"]):
            CommandsTest.run(session, ["app", "run", str(app), "--target", "fake", *words])
        assert [product.request.architectures for product in CommandsTest.RunningBackend.launched] == [("x86_64",), None, ("arm64",)]

    def test_a_run_refuses_a_device_for_a_target_of_this_machine(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        session = CommandsTest.session(fixture, monkeypatch)
        session.registry = fixture.registry([CommandsTest.ServingBackend])
        with pytest.raises(UnsupportedTargetError, match=re.escape('The target "server" runs on this machine, so "app run" takes no "--device" for it. Name the target of the device with "--target"')):
            CommandsTest.run(session, ["app", "run", str(app), "--target", "server", "--device", "emulator-5554"])

    def test_hands_the_words_after_the_separator_to_the_app_and_refuses_them_where_no_app_starts(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        session = CommandsTest.session(fixture, monkeypatch)
        session.registry = fixture.registry([CommandsTest.RunningBackend])
        monkeypatch.setattr(AppPipeline, "resolve", lambda pipeline, request, build_sdk: request)
        monkeypatch.setattr(AppPipeline, "require", lambda pipeline, resolved, operation: None)
        monkeypatch.setattr(RunBuilds, "digest", staticmethod(lambda product: "stamp"))
        monkeypatch.setattr(AppPipeline, "prepare", lambda pipeline, resolved: resolved)
        monkeypatch.setattr(AppPipeline, "build", lambda pipeline, prepared: CommandsTest.Built(tmp_path, prepared))
        monkeypatch.setattr(AppPipeline, "verify", lambda pipeline, product: VerificationReport(checks=()))
        CommandsTest.RunningBackend.launched.clear()
        CommandsTest.RunningBackend.launches.clear()
        CommandsTest.RunningBackend.restarts = 1

        CommandsTest.run(session, ["app", "run", str(app), "--target", "fake", "--", "--test", "PLG-030", "--"])
        assert [launch.arguments for launch in CommandsTest.RunningBackend.launches] == [("--test", "PLG-030", "--")] * 2
        assert len(CommandsTest.RunningBackend.launched) == 2
        assert [product.request.spare for product in CommandsTest.RunningBackend.launched] == [False, True]
        with pytest.raises(InvalidOptionError, match='The command "haylen app build" takes no arguments after "--"'):
            CommandsTest.run(session, ["app", "build", str(app), "--", "--test"])

    def test_a_run_with_the_server_starts_it_first_hands_the_app_its_address_and_ends_it_with_the_app(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        session = CommandsTest.session(fixture, monkeypatch)
        session.registry = fixture.registry([CommandsTest.RunningBackend, CommandsTest.ServingBackend])
        monkeypatch.setattr(AppPipeline, "resolve", lambda pipeline, request, build_sdk: request)
        monkeypatch.setattr(AppPipeline, "require", lambda pipeline, resolved, operation: None)
        monkeypatch.setattr(RunBuilds, "digest", staticmethod(lambda product: "stamp"))
        monkeypatch.setattr(AppPipeline, "prepare", lambda pipeline, resolved: resolved)
        monkeypatch.setattr(AppPipeline, "build", lambda pipeline, prepared: CommandsTest.Built(tmp_path, prepared))
        monkeypatch.setattr(AppPipeline, "verify", lambda pipeline, product: VerificationReport(checks=()))
        CommandsTest.RunningBackend.launched.clear()
        CommandsTest.RunningBackend.launches.clear()
        CommandsTest.RunningBackend.restarts = 0

        port = str(DevelopmentFixture.free_port())
        result = CommandsTest.run(session, ["app", "run", str(app), "--target", "fake", "--with-server", "--server-port", port, "--", "--level", "3"])
        server, client = CommandsTest.RunningBackend.launches
        assert server.arguments == ("--port", port, "--level", "3")
        assert client.arguments_at("127.0.0.1") == ("--server", f"127.0.0.1:{port}", "--level", "3")
        assert client.arguments_at("fd11::1")[1] == f"[fd11::1]:{port}"
        assert [getattr(launched, "path", launched) for launched in CommandsTest.RunningBackend.launched] == [tmp_path, tmp_path, "The server ended."]
        assert [launched.request.target for launched in CommandsTest.RunningBackend.launched[:2]] == ["server", "fake"]
        assert "server" in result

    @pytest.mark.parametrize(
        ("words", "problem"),
        [
            (["--target", "fake", "--with-server", "--config", "Release"], 'so the command takes no "--config Release"'),
            (["--target", "fake", "--server-port", "7500"], 'Add "--with-server" to the command.'),
            (["--target", "server", "--with-server"], 'The target "server" is the server itself'),
        ],
    )
    def test_a_run_with_a_server_that_cannot_play_beside_the_app_stops_before_anything_builds(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, words: list[str], problem: str):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        session = CommandsTest.session(fixture, monkeypatch)
        session.registry = fixture.registry([CommandsTest.RunningBackend, CommandsTest.ServingBackend])
        with pytest.raises(InvalidOptionError, match=re.escape(problem)):
            CommandsTest.run(session, ["app", "run", str(app), *words])

    def test_the_release_that_a_build_follows_needs_the_release_configuration(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        shipped = tmp_path / "shipped"
        shipped.mkdir()
        session = CommandsTest.session(fixture, monkeypatch)
        parser, _ = Application.parser()

        debug = parser.parse_args(["app", "build", str(app), "--target", "fake", "--previous-release", str(shipped)])
        with pytest.raises(InvalidOptionError, match=re.escape('takes "--config Release"')):
            Arguments.request(debug, session, debug.previous_release)

        release = parser.parse_args(["app", "build", str(app), "--target", "fake", "--config", "Release", "--previous-release", str(shipped)])
        assert Arguments.request(release, session, release.previous_release).previous_release == shipped.resolve()

    def test_a_new_app_names_a_category_and_an_identifier_only_when_the_command_gives_them(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        session = CommandsTest.session(ToolingFixture(tmp_path), monkeypatch)
        notes = CommandsTest.run(session, ["app", "new", str(tmp_path / "notes")])
        puzzle = CommandsTest.run(session, ["app", "new", str(tmp_path / "puzzle"), "--category", "game", "--identifier", "com.example.puzzle"])

        assert (notes["category"], notes["identifier"], puzzle["category"], puzzle["identifier"]) == (None, None, "game", "com.example.puzzle")
        plain = json.loads((tmp_path / "notes" / "haylen.json").read_text(encoding="utf-8"))
        assert "category" not in plain and "identifier" not in plain
        assert json.loads((tmp_path / "notes" / "plugins" / "app" / "plugin.json").read_text(encoding="utf-8"))["parts"]["android"]["class"] == "com.haylen.plugins.app.AppPlugin"
        named = json.loads((tmp_path / "puzzle" / "haylen.json").read_text(encoding="utf-8"))
        assert list(named)[:6] == ["name", "identifier", "version", "build", "category", "description"]
        assert json.loads((tmp_path / "puzzle" / "plugins" / "app" / "plugin.json").read_text(encoding="utf-8"))["parts"]["android"]["class"] == "com.example.puzzle.app.AppPlugin"

    def test_content_publishes_to_the_channel_that_the_app_follows_unless_the_command_names_another(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        session = CommandsTest.session(fixture, monkeypatch)
        releases = SimpleNamespace(publish=lambda source, profile, channel, tree: f"Published to {channel}.")
        monkeypatch.setattr(ContentArguments, "releases", staticmethod(lambda session: releases))
        updates = {"baseUrl": "https://example.com/content/"}
        cases = (({}, [], "stable"), ({"updates": {**updates, "channel": "beta"}}, [], "beta"), ({"updates": {**updates, "channel": "beta"}}, ["--channel", "nightly"], "nightly"))
        for content, words, channel in cases:
            app = fixture.app({"content": content})
            result = CommandsTest.run(session, ["content", "publish", str(app), "--target", "fake", "--output", str(tmp_path / "tree"), *words])
            assert (result["channel"], result["report"]) == (channel, [f"Published to {channel}."])

    def test_content_publish_warns_when_the_platforms_of_a_profile_get_other_formats(self, tmp_path: Path):
        warnings = []
        targets = [SimpleNamespace(platform=platform, release_profile=profile) for platform, profile in (("ios", "apple"), ("tvos", "apple"), ("web", "web"))]
        session = SimpleNamespace(registry=SimpleNamespace(targets=lambda: targets), terminal=SimpleNamespace(warning=lambda message, *notes: warnings.append(message)))
        app = AppManifest.load(ToolingFixture(tmp_path).app({"textures": {"profiles": {"ui": {"formats": {"ios": ["astc"]}}}}}))
        source = SimpleNamespace(app=app, package=SimpleNamespace(platform="ios"))

        ContentPublishCommand.warn_formats(session, source, "web")
        assert warnings == []
        ContentPublishCommand.warn_formats(session, source, "apple")
        assert warnings == ['The platforms "ios" and "tvos" download the same published content, and "ui" of "textures.profiles" gives them different formats. This content holds those of "ios".']

    def test_the_zip_of_an_app_carries_its_prepared_assets(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({"textures": {"profiles": {"ui": {}}, "rules": [{"match": "ui/**", "profile": "ui"}]}})
        (app / "content" / "ui").mkdir()
        (app / "content" / "ui" / "coin.png").write_bytes(b"image")
        session = CommandsTest.session(fixture, monkeypatch)
        CommandsTest.shader_tool(fixture, monkeypatch)
        monkeypatch.setattr(ContentTool, "shader_features", lambda tool, folder: ShaderFeatures(draws3d=False, left_out=()))
        monkeypatch.setattr(ModelTool, "texture", lambda tool, image, texture, formats, profile: texture.write_bytes(b"texture"))

        result = CommandsTest.run(session, ["app", "zip", str(app), "-o", str(tmp_path / "app.zip")])
        with zipfile.ZipFile(tmp_path / "app.zip") as archive:
            assert archive.read("content/ui/coin.png") == b"texture"
            assert len(archive.namelist()) == result["fileCount"]

    def test_the_plugin_list_names_the_plugin_folders_that_the_app_does_not_list(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({"plugins": {"kit": {}}})
        fixture.plugin(app, "kit", {})
        fixture.plugin(app, "stray", {})

        listed = CommandsTest.run(CommandsTest.session(fixture, monkeypatch), ["plugin", "list", str(app)])
        assert [(plugin["id"], plugin["listed"]) for plugin in listed["plugins"]] == [("kit", True), ("stray", False)]
        lines = fixture.output.getvalue().splitlines()
        assert lines[:2] == ["Plugins  2", "  Plugin  Version  Platforms  Source         State"]
        assert lines[3] == "  stray   1.0.0    fake       plugins/stray  \u25cb Not listed"

    def test_devices_print_the_groups_that_the_backends_declare_in_their_order_and_a_group_of_every_other_system(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        session = CommandsTest.session(fixture, monkeypatch)
        session.registry = fixture.registry([CommandsTest.DeviceBackend])
        CommandsTest.run(session, ["devices"])

        assert fixture.output.getvalue().splitlines() == [
            "Android  1",
            "  Name        Kind       System       State           Identifier",
            "  Pixel_10a   Emulator   Android 17   \u25cf Ready         emulator-5554",
            "",
            "iOS and iPadOS  3",
            "  Name        Kind       System       State           Identifier",
            "  My iPhone   Device     iOS 27.2.1   \u00d7 Disconnected  00008110-001428CC0CD0401E",
            "  iPad (A16)  Simulator  iPadOS 27.2  \u25cf Booted        SIM-NEW",
            "  iPhone 17   Simulator  iOS 26.0     \u25cb Shutdown      SIM-OLD",
            "",
            "fakeos  1",
            "  Name        Kind       System       State           Identifier",
            "  Dev kit     Device     fakeos       \u25cf Ready         CONSOLE",
        ]

    def test_the_json_of_devices_holds_every_field_of_every_device_and_the_terminal_prints_nothing(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        session = CommandsTest.session(fixture, monkeypatch, structured=True)
        session.registry = fixture.registry([CommandsTest.DeviceBackend])
        listed = CommandsTest.run(session, ["devices"])

        assert listed == {"devices": [{"backend": "fake", **device.describe()} for device in CommandsTest.DeviceBackend.DEVICES], "problems": []}
        assert listed["devices"][0] == {
            "backend": "fake",
            "identifier": "SIM-OLD",
            "name": "iPhone 17",
            "kind": "simulator",
            "system": "iOS",
            "version": "26.0",
            "state": "shutdown",
            "targets": ["ios-simulator"],
        }
        assert fixture.output.getvalue() == ""

    def test_the_doctor_sums_up_the_targets_in_a_table_and_lists_every_problem_once(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        CommandsTest.run(CommandsTest.session(fixture, monkeypatch), ["doctor"])
        lines = fixture.output.getvalue().splitlines()

        assert lines[0] == f"Haylen {Repository.engine_version()} on {Host.system()} {Host.architecture()}"
        assert lines[2:6] == [
            "Targets  2",
            "  Target          Backend  Engine port  SDK  State",
            "  fake            fake     \u2014            \u2014    \u2717 Problems",
            "  fake-simulator  fake     \u2014            \u2014    \u2717 Problems",
        ]
        assert lines[7] == "Problems  2"
        assert lines[8].startswith('  \u2717 No installed engine port builds the engine for "fake"')

    def test_the_doctor_shows_what_the_engine_port_of_a_target_needs_beside_the_tools_of_its_backend(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        fixture.sdk()
        session = CommandSession(fixture.context, False)
        session.registry = BackendRegistry(fixture.context, [("FakeBackend", lambda: FakeBackend)], [("LackingPort", lambda: CommandsTest.LackingPort)])

        CommandsTest.run(session, ["doctor", "--target", "fake"])
        lines = fixture.output.getvalue().splitlines()

        assert lines[4].split()[-1] == "Problems"
        assert "  \u2717 fakecc  \u2014        \u2014" in lines
        assert f"  \u2717 {CommandsTest.LackingPort.PROBLEM}" in lines

    def test_the_doctor_lists_blender_as_an_optional_tool_with_how_to_install_it(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        CommandsTest.run(CommandsTest.session(fixture, monkeypatch), ["doctor"])
        lines = fixture.output.getvalue().splitlines()
        start = lines.index("Optional tools  1")

        assert lines[start + 2].split() == ["\u25cb", "Blender", "\u2014", *DoctorCommand.BLENDER_USE.split(), "\u2014"]
        assert lines[start + 3] == f"  \u25cb No Blender was found, which converts models of other formats than glTF. {Blender.INSTALL.replace('`', '')}"

    def test_the_json_of_the_doctor_keeps_its_fields(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        fixture.sdk()
        described = CommandsTest.run(CommandsTest.session(fixture, monkeypatch, structured=True), ["doctor", "--target", "fake"])

        target = described["targets"][0]
        assert list(described) == ["host", "problems", "targets", "optionalTools"]
        assert [(tool["name"], tool["path"], tool["use"]) for tool in described["optionalTools"]] == [("Blender", None, DoctorCommand.BLENDER_USE)]
        assert list(target) == ["target", "backend", "operations", "port", "sdk", "tools", "problems", "ready"]
        assert target["port"].startswith('No installed engine port builds the engine for "fake"')
        assert target["sdk"].endswith("(Release)")
        assert (target["tools"], target["problems"], target["ready"]) == ([], [], True)
        assert fixture.output.getvalue() == ""

    def test_inspect_shows_the_settings_of_the_target_with_their_origins(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        CommandsTest.shader_tool(fixture, monkeypatch)
        app = fixture.app({"platforms": {"fake": {"signing": "team", "minimumSystemVersion": "2.0"}}})
        origin = f"{fixture.resolve(app).app.origin} at platforms.fake.signing"

        CommandsTest.run(CommandsTest.session(fixture, monkeypatch), ["project", "inspect", str(app), "--target", "fake"])
        lines = fixture.output.getvalue().splitlines()
        settings = lines.index("Settings  2")
        assert re.fullmatch(r"  Setting +Value +Origin", lines[settings + 1])
        assert re.fullmatch(r'  platforms\.fake\.screens +\["small", "large"\] +The default of the backend', lines[settings + 2])
        assert re.fullmatch(rf'  platforms\.fake\.signing +"team" +{re.escape(fixture.resolve(app).app.origin)}', lines[settings + 3])

        described = CommandsTest.run(CommandsTest.session(fixture, monkeypatch, structured=True), ["project", "inspect", str(app), "--target", "fake"])
        default = f"the default of the backend, since {fixture.resolve(app).app.origin} sets no platforms.fake.screens"
        assert described["targets"][0]["settings"] == {"fake": {"screens": {"value": ["small", "large"], "origin": default}, "signing": {"value": "team", "origin": origin}}}

    def test_inspect_shows_the_conditions_of_the_contributions_with_their_results(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        CommandsTest.shader_tool(fixture, monkeypatch)
        app = fixture.app({"plugins": {"kit": {"parameters": {"mode": "car"}}}})
        package = {"type": "fake.package", "platforms": ["fake"], "version": "1"}
        contributions = [
            {**package, "url": "https://example.com/car", "when": {"parameter": "mode", "equals": "car"}},
            {**package, "url": "https://example.com/tv", "when": {"parameter": "mode", "in": ["tv"]}},
        ]
        fixture.plugin(app, "kit", {"parameters": {"mode": {"type": "string", "description": "Where the kit runs."}}, "contributions": contributions})

        CommandsTest.run(CommandsTest.session(fixture, monkeypatch), ["project", "inspect", str(app), "--target", "fake"])
        lines = fixture.output.getvalue().splitlines()
        conditions = lines.index("Conditions  2")
        assert re.fullmatch(r"  Type +Owner +Condition +Result", lines[conditions + 1])
        assert re.fullmatch(r'  fake\.package +kit +The parameter "mode" is "car"\. +Holds', lines[conditions + 2])
        assert re.fullmatch(r'  fake\.package +kit +The parameter "mode" is "tv"\. +Does not hold', lines[conditions + 3])

    def test_inspect_shows_the_variants_and_the_bytes_of_the_shader_packages_of_3d_that_the_app_keeps_without_writing_them(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        sdk = fixture.sdk()
        tool = CommandsTest.shader_tool(fixture, monkeypatch)
        app = fixture.app({"graphics3d": {"features": ["shadows"]}})

        CommandsTest.run(CommandsTest.session(fixture, monkeypatch), ["project", "inspect", str(app), "--target", "fake"])
        lines = fixture.output.getvalue().splitlines()
        shaders = lines.index("Shaders of 3D  2")
        assert re.fullmatch(r"  Package +Variants +Bytes", lines[shaders + 1])
        assert re.fullmatch(r"  mesh3d +16 of 300 +420 KB of 2\.9 MB", lines[shaders + 2])
        assert re.fullmatch(r"  occlusion3d +0 of 2 +0 KB of 100 KB", lines[shaders + 3])
        assert tool.commands == [["shaders", "--app", str(app), "--sdk", str(sdk.folder / "share" / "haylen" / "shaders"), "--json"]]

        described = CommandsTest.run(CommandsTest.session(fixture, monkeypatch, structured=True), ["project", "inspect", str(app), "--target", "fake"])
        assert described["shaders"]["packages"][0] == {"name": "mesh3d", "keptVariants": 16, "variants": 300, "bytes": 420_000, "fullBytes": 2_870_000}
        assert not (tmp_path / "apps").exists()

    def test_an_sdk_without_the_shader_packages_of_3d_stops_with_the_command_that_builds_it_again(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        sdk = fixture.sdk()
        (sdk.folder / "share" / "haylen" / "shaders" / "haylen-shaders").rmdir()
        tool = CommandsTest.shader_tool(fixture, monkeypatch)

        with pytest.raises(IncompatibleSdkError) as raised:
            CommandsTest.run(CommandsTest.session(fixture, monkeypatch), ["project", "inspect", str(fixture.app({})), "--target", "fake"])
        build = '"haylen sdk build --target fake --config Release"'
        assert raised.value.message == f'The SDK `{sdk.folder.as_posix()}` of "fake" is incomplete, since it holds no shader packages of 3D. Build it again with {build}.'
        assert tool.commands == []

    def test_the_release_of_the_content_build_carries_the_shader_packages_of_3d_of_its_target(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        fixture.sdk()
        tool = CommandsTest.shader_tool(fixture, monkeypatch)
        session = CommandSession(fixture.context, False)
        session.registry = fixture.registry()

        source = session.pipeline.release_package(fixture.app({"graphics3d": {"features": ["shadows"]}}), "fake", None)

        assert "haylen-shaders/mesh3d.shader" in source.package.files()
        assert [command[:1] + command[-3:] for command in tool.commands] == [["shaders", "--output", str(source.package.shaders), "--json"]]

    def test_a_cpp_app_without_lua_runs_and_warns_once_about_its_lua_files(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"kind": "cpp", "cpp": {"sources": ["src"]}})
        (app / "src").mkdir()
        (app / "source").mkdir()

        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        CommandsTest.shader_tool(fixture, monkeypatch)
        session = CommandSession(fixture.context, False)
        session.registry = fixture.registry()
        resolved = session.pipeline.resolve(ProductRequest(app, "fake", Configuration.DEBUG, Configuration.RELEASE, None), build_sdk=False)
        assert not resolved.app.runs_lua
        assert fixture.output.getvalue().count('"cpp.lua"') == 1
        assert 'Set "cpp.lua" to true in it to run them.' in fixture.output.getvalue()

    def test_the_doctor_says_that_a_pinned_tool_not_downloaded_yet_comes_with_the_first_build(self):
        missing = {"name": "Gradle", "version": "9.8.2", "path": None, "problem": None}
        found = {"name": "cmake", "version": "cmake version 4.4.3", "path": "/opt/homebrew/bin/cmake", "problem": None}
        broken = {"name": "Xcode", "version": None, "path": None, "problem": 'The command "xcodebuild" does not run.'}
        assert [DoctorCommand.version(tool) for tool in (missing, found, broken)] == ["9.8.2", "4.4.3", ""]
        assert [DoctorCommand.tool_path(tool) for tool in (missing, found, broken)] == ["Downloads with the first build", "/opt/homebrew/bin/cmake", ""]
        assert [DoctorCommand.tool_cell(tool).sign for tool in (missing, found, broken)] == [Terminal.Sign.IDLE, Terminal.Sign.READY, Terminal.Sign.FAILED]

    def test_an_app_build_builds_the_sdk_that_no_installed_sdk_of_the_sources_holds_while_an_inspection_never_builds(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        # Every build writes its shader packages of 3D with the content tool of an installed SDK of this machine.
        HostToolsFixture.sdk(tmp_path / "sdk" / "host", revision=ToolingFixture.REVISION)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        fixture.sdk(revision="b" * 64)
        requests: list[SdkRequest] = []
        session = CommandsTest.building_session(fixture, requests)
        request = ProductRequest(fixture.app({}), "fake", Configuration.DEBUG, Configuration.RELEASE, ("arm64",))
        with pytest.raises(IncompatibleSdkError, match="other engine sources"):
            session.pipeline.resolve(request, build_sdk=False)

        resolved = session.pipeline.resolve(request, build_sdk=True)
        session.pipeline.resolve(request, build_sdk=True)
        assert [(built.targets, built.architectures, built.configuration) for built in requests] == [(("fake-device",), ("arm64",), Configuration.RELEASE)]
        assert resolved.primary.sdk.manifest.revision == ToolingFixture.REVISION
        assert AppPipeline.SDK_BUILD_NOTE in fixture.output.getvalue()

        # A project that fails to resolve, such as one whose plugin does not support the target, fails before any SDK builds.
        broken = fixture.app({"plugins": {"kit": {}}}, name="broken")
        fixture.plugin(broken, "kit", {"platforms": ["elsewhere"]})
        with pytest.raises(UnsupportedTargetError, match='The plugin "kit" does not support "fake"'):
            session.pipeline.resolve(ProductRequest(broken, "fake", Configuration.DEBUG, Configuration.RELEASE, ("x86_64",)), build_sdk=True)
        assert len(requests) == 1

    @staticmethod
    def building_session(fixture: ToolingFixture, requests: list[SdkRequest]) -> CommandSession:
        """A session whose engine port records the SDKs it builds and installs them in the fixture."""
        port = functools.partial(CommandsTest.BuildingPort, fixture=fixture, requests=requests)
        session = CommandSession(fixture.context, False)
        session.registry = BackendRegistry(fixture.context, [("FakeBackend", lambda: FakeBackend)], [("BuildingPort", lambda: port)])
        return session

    def test_a_build_never_stops_on_or_names_an_sdk_of_other_targets_that_this_tooling_cannot_use(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        # Every build writes its shader packages of 3D with the content tool of an installed SDK of this machine.
        HostToolsFixture.sdk(tmp_path / "sdk" / "host", revision=ToolingFixture.REVISION)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        fixture.unusable_sdk("other-older", system="otheros")
        fixture.unusable_sdk("other-damaged", system="otheros", damaged=True)
        fixture.sdk()
        requests: list[SdkRequest] = []
        session = CommandsTest.building_session(fixture, requests)

        resolved = session.pipeline.resolve(ProductRequest(fixture.app({}), "fake", Configuration.DEBUG, Configuration.RELEASE, ("arm64",)), build_sdk=True)

        assert resolved.primary.sdk.manifest.revision == ToolingFixture.REVISION
        assert requests == []
        assert "other-" not in fixture.output.getvalue()

    def test_an_sdk_of_the_target_that_an_older_haylen_built_is_built_again_and_an_inspection_says_how(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        # Every build writes its shader packages of 3D with the content tool of an installed SDK of this machine.
        HostToolsFixture.sdk(tmp_path / "sdk" / "host", revision=ToolingFixture.REVISION)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        fixture.unusable_sdk("fake-release")
        requests: list[SdkRequest] = []
        session = CommandsTest.building_session(fixture, requests)
        request = ProductRequest(fixture.app({}), "fake", Configuration.DEBUG, Configuration.RELEASE, ("arm64",))

        with pytest.raises(IncompatibleSdkError, match=re.escape('No installed SDK holds the engine for "fake" on "arm64". Build it with "haylen sdk build --target fake --config Release".')):
            session.pipeline.resolve(request, build_sdk=False)
        session.pipeline.resolve(request, build_sdk=True)

        assert [(built.targets, built.architectures) for built in requests] == [(("fake-device",), ("arm64",))]
        assert AppPipeline.SDK_BUILD_NOTE in fixture.output.getvalue()
        assert not re.search(r"\[\d+\]|libraries", fixture.output.getvalue())

    def test_a_record_that_an_older_haylen_wrote_is_prepared_again_or_named_in_plain_words(self, tmp_path: Path):
        folders = ProductFolders(tmp_path)
        folders.project.mkdir()
        (folders.project / PreparationState.FILE).write_text(json.dumps({"generator": "0.0.0"}), encoding="utf-8")
        assert PreparationState.read(folders) is None

        (tmp_path / PluginLock.FILE).write_text(json.dumps({"plugins": []}), encoding="utf-8")
        with pytest.raises(InvalidManifestError) as raised:
            PluginLock.load(tmp_path)
        assert raised.value.message.endswith('is damaged or an older version of Haylen wrote it. Delete it and pin each plugin again with "haylen plugin update <plugin>".')
        assert "{" not in raised.value.message

    def test_the_doctor_and_the_sdk_list_show_an_sdk_that_an_older_haylen_built_and_a_damaged_one_in_plain_words(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        older = fixture.unusable_sdk("fake-release")
        damaged = fixture.unusable_sdk("web-release", damaged=True)
        rebuild = f'The SDK of "fake" in {older.as_posix()} was built by an older version of Haylen. Build it again with "haylen sdk build --target fake".'

        CommandsTest.run(CommandsTest.session(fixture, monkeypatch), ["doctor"])
        lines = fixture.output.getvalue().splitlines()
        assert re.fullmatch("  fake +fake +— +— +\u00d7 Built by an older Haylen", lines[4])
        assert f"  ✗ {rebuild}" in lines
        assert f'  ✗ The SDK in {damaged.as_posix()} cannot be read, since its file "haylen-sdk.json" is damaged. Build it again with "haylen sdk build --target <target>".' in lines
        described = CommandsTest.run(CommandsTest.session(fixture, monkeypatch, structured=True), ["doctor", "--target", "fake"])
        assert described["targets"][0]["sdk"] == rebuild.replace(older.as_posix(), f"`{older.as_posix()}`")

        fixture.output.seek(0)
        fixture.output.truncate()
        CommandsTest.run(CommandsTest.session(fixture, monkeypatch), ["sdk", "list"])
        printed = fixture.output.getvalue()
        # The doctor printed before, so the first group starts after a blank line.
        lines = printed.splitlines()[1:]
        assert lines[0] == "SDKs  2"
        assert re.fullmatch(rf"  {re.escape(older.as_posix())} +— +— +— +\u00d7 Built by an older Haylen", lines[2])
        assert re.fullmatch(rf"  {re.escape(damaged.as_posix())} +— +— +— +\u00d7 Unreadable", lines[3])
        assert f"  \u00d7 {rebuild}" in lines
        assert not re.search(r"\[\d+\]|libraries", printed)
        listed = CommandsTest.run(CommandsTest.session(fixture, monkeypatch, structured=True), ["sdk", "list"])
        assert listed["sdks"] == []
        assert [(entry["folder"], entry["readable"]) for entry in listed["unusable"]] == [(str(older.resolve()), True), (str(damaged.resolve()), False)]

    def test_a_build_builds_the_sdk_of_this_machine_that_carries_the_host_tools_when_none_holds_them(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        fixture.sdk()
        HostToolsFixture.sdk(tmp_path / "sdk" / "stale", revision="b" * 64)
        requests: list[SdkRequest] = []
        port = functools.partial(CommandsTest.HostPort, folder=tmp_path, requests=requests)
        session = CommandSession(fixture.context, False)
        session.registry = BackendRegistry(fixture.context, [("HostBackend", lambda: CommandsTest.HostBackend)], [("FakePort", lambda: FakePort), ("HostPort", lambda: port)])
        app = fixture.app({})
        release = ProductRequest(app, "fake", Configuration.RELEASE, Configuration.RELEASE, ("arm64",))
        # A command that only reads the product stops at the missing content tool with the command that builds it, and builds nothing.
        with pytest.raises(IncompatibleSdkError, match="haylen sdk build --target fake-host"):
            session.pipeline.resolve(release, build_sdk=False)
        assert requests == []

        # Every build writes the shader packages of 3D with the content tool, so a Debug build builds its SDK too, once.
        session.pipeline.resolve(ProductRequest(app, "fake", Configuration.DEBUG, Configuration.RELEASE, ("arm64",)), build_sdk=True)
        session.pipeline.resolve(release, build_sdk=True)
        assert [(built.targets, built.architectures, built.configuration) for built in requests] == [(("fake-host-port",), None, Configuration.RELEASE)]
        assert AppPipeline.HOST_TOOLS_NOTE in fixture.output.getvalue()
        assert ContentTool.locate(fixture.context, session.registry).executable == tmp_path / "sdk" / "host" / "bin" / Host.executable(ContentTool.TOOL.name)
        assert ModelTool.locate(fixture.context, session.registry).executable == tmp_path / "sdk" / "host" / "bin" / Host.executable(ModelTool.TOOL.name)

    def test_sdks_join_only_with_one_port_sources_and_configuration_whose_port_declares_joining(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        release = fixture.sdk()
        debug = fixture.sdk(configuration="Debug")
        session = CommandsTest.session(fixture, monkeypatch)
        session.registry = BackendRegistry(fixture.context, [("FakeBackend", lambda: FakeBackend)], [("FakePort", lambda: FakePort)])
        with pytest.raises(IncompatibleSdkError, match="do not join"):
            CommandsTest.run(session, ["sdk", "join", str(release.folder), str(debug.folder)])
        with pytest.raises(MissingOperationError, match='The engine port "fake" does not join SDKs'):
            CommandsTest.run(session, ["sdk", "join", str(release.folder), str(fixture.sdk(architectures=("arm64",)).folder)])
