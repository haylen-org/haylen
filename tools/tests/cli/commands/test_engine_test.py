from pathlib import Path

import pytest

from haylen.cli.application import Application
from haylen.cli.command_session import CommandSession
from haylen.cli.commands.engine_test import EngineTestCommand
from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.engine.android_library_tests import AndroidLibraryTests
from haylen.engine.engine_tests import EngineTests
from haylen.engine.firefox_checks import FirefoxChecks
from haylen.engine.plugin_library_check import PluginLibraryCheck
from haylen.engine.safari_checks import SafariChecks
from haylen.engine.suite_shard import SuiteShard
from haylen.engine.web_checks import WebChecks
from haylen.engine.web_gpu_tests import WebGpuTests
from haylen.toolchains.build_tools import BuildTools
from tests.support.recorded_commands import RecordedCommands


class EngineTestCommandTest:
    """The command "haylen engine test" sends each request to the tests it names, and refuses what a platform cannot run before anything builds."""

    @staticmethod
    def run(tmp_path, *words: str) -> RecordedCommands:
        parser, commands = Application.parser()
        arguments = parser.parse_args(["engine", "test", *words])
        recorded = RecordedCommands(tmp_path)
        commands[arguments.command_path].run(arguments, CommandSession(recorded.context, False))
        return recorded

    def test_the_simulators_mac_catalyst_android_and_devices_take_only_the_gpu_tests(self, tmp_path):
        for target in ("ios-simulator", "tvos-simulator", "visionos-simulator", "catalyst", "android", "ios", "tvos", "visionos"):
            with pytest.raises(UnsupportedTargetError, match=f'The target "{target}" runs only the GPU tests'):
                EngineTestCommandTest.run(tmp_path, "--target", target)

    def test_a_desktop_that_is_not_this_machine_runs_nothing(self, tmp_path, monkeypatch):
        other = next(name for name in EngineTestCommand.DESKTOPS if name != Host.system())
        monkeypatch.setattr(EngineTests, "run", lambda *arguments: pytest.fail("The engine tests ran for another desktop."))
        for extra in ([], ["--gpu"]):
            with pytest.raises(UnsupportedTargetError, match=f'The tests of "{other}" run on a "{other}" machine'):
                EngineTestCommandTest.run(tmp_path, "--target", other, *extra)

    def test_on_the_web_a_graphics_api_names_the_api_of_the_checks_unless_the_gpu_tests_run(self, tmp_path, monkeypatch):
        called = []
        monkeypatch.setattr(WebChecks, "run", lambda self, api, shard: called.append(("checks", api)) or {})
        monkeypatch.setattr(WebGpuTests, "run", lambda self, configuration, api: called.append(("gpu", api)) or {})
        EngineTestCommandTest.run(tmp_path, "--target", "web", "--graphics-api", "webGl2")
        EngineTestCommandTest.run(tmp_path, "--gpu", "--target", "web", "--graphics-api", "webGl2")
        assert called == [("checks", "webGl2"), ("gpu", "webGl2")]

    def test_the_checks_of_the_web_draw_only_through_the_apis_of_the_web(self, tmp_path):
        with pytest.raises(UnsupportedTargetError, match='draw through "webGpu" or "webGl2", not "metal"'):
            EngineTestCommandTest.run(tmp_path, "--target", "web", "--graphics-api", "metal")

    def test_firefox_and_safari_run_the_checks_of_the_web_in_their_own_browser(self, tmp_path, monkeypatch):
        called = []
        monkeypatch.setattr(FirefoxChecks, "run", lambda self, api: called.append(("firefox", api)) or {})
        monkeypatch.setattr(SafariChecks, "run", lambda self, device: called.append(("safari", device)) or {})
        EngineTestCommandTest.run(tmp_path, "--target", "web", "--browser", "firefox", "--graphics-api", "webGl2")
        EngineTestCommandTest.run(tmp_path, "--target", "web", "--browser", "safari", "--device", "iPhone 17")
        assert called == [("firefox", "webGl2"), ("safari", "iPhone 17")]

    def test_firefox_and_safari_take_only_the_checks_of_the_web(self, tmp_path):
        for browser in ("firefox", "safari"):
            for extra in (["--target", Host.system()], ["--target", "web", "--gpu"], ["--target", "web", "--shard", "1/2"]):
                with pytest.raises(UnsupportedTargetError, match=f'The option "--browser {browser}" runs the checks of the web in that browser'):
                    EngineTestCommandTest.run(tmp_path, "--browser", browser, *extra)
        with pytest.raises(UnsupportedTargetError, match='take no "--device"'):
            EngineTestCommandTest.run(tmp_path, "--target", "web", "--browser", "firefox", "--device", "iPhone 17")
        with pytest.raises(UnsupportedTargetError, match='take no "--graphics-api"'):
            EngineTestCommandTest.run(tmp_path, "--target", "web", "--browser", "safari", "--graphics-api", "webGl2")

    def test_the_tests_of_the_android_libraries_run_alone_on_android(self, tmp_path, monkeypatch):
        called = []
        monkeypatch.setattr(AndroidLibraryTests, "run", lambda self, configuration, device: called.append((configuration, device)) or {})
        EngineTestCommandTest.run(tmp_path, "--libraries", "--target", "android", "--device", "emulator-5554")
        assert called == [("Debug", "emulator-5554")]
        for extra in (["--target", Host.system()], ["--target", "android", "--gpu"]):
            with pytest.raises(UnsupportedTargetError, match='The option "--libraries" runs the tests of the Android libraries of the engine alone'):
                EngineTestCommandTest.run(tmp_path, "--libraries", *extra)

    def test_the_port_takes_no_gpu_tests(self, tmp_path):
        with pytest.raises(UnsupportedTargetError, match='The option "--port" builds the test port for this machine, so it takes neither "--gpu"'):
            EngineTestCommandTest.run(tmp_path, "--port", "--gpu")

    def test_the_engine_tests_build_every_target_of_the_tree_and_run_both_programs_in_one_run_of_ctest(self, tmp_path, monkeypatch):
        built = []
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path)
        monkeypatch.setattr(EngineTree, "ensure", lambda self, command, env=None: None)
        monkeypatch.setattr(EngineTree, "command", lambda self, configuration, *options: ["cmake", *options])
        monkeypatch.setattr(EngineTree, "build", lambda self, targets, configuration, *arguments: built.append(list(targets)))
        monkeypatch.setattr(type(BuildTools.CTEST), "require", lambda self: Path(self.name))
        recorded = RecordedCommands(tmp_path)
        EngineTests(recorded.context).run("Debug", None, [], None)
        assert built == [[]], "The engine tests build every target of the tree, the GPU tests and the player of this machine among them."
        assert [command[0] for command in recorded.commands] == ["ctest"]

    def test_a_shard_runs_its_part_of_the_engine_tests_through_the_numbers_of_ctest(self, tmp_path, monkeypatch):
        called = []
        monkeypatch.setattr(EngineTests, "run", lambda self, configuration, sanitizer, targets, shard: called.append((sanitizer, targets, shard)) or {})
        EngineTestCommandTest.run(tmp_path, "--sanitizer", "address", "--shard", "2/4")
        assert called == [("address", [], SuiteShard(2, 4))]
        assert SuiteShard(2, 4).ctest_arguments() == ["--tests-information", "2,,4"]

    def test_a_shard_names_a_part_that_exists_of_the_engine_tests_alone(self, tmp_path):
        for text, problem in (("0/4", "names no part"), ("5/4", "names no part"), ("2", "is not a part"), ("two/four", "is not a part")):
            with pytest.raises(InvalidOptionError, match=f'The shard "{text}" {problem} of the tests.'):
                SuiteShard.parse(text)
        with pytest.raises(UnsupportedTargetError, match='"--shard" splits the engine tests'):
            EngineTestCommandTest.run(tmp_path, "--gpu", "--shard", "1/2")
        with pytest.raises(UnsupportedTargetError, match='"--shard" splits the engine tests'):
            EngineTestCommandTest.run(tmp_path, "--target", "android", "--shard", "1/2")
        with pytest.raises(UnsupportedTargetError, match='"--shard" splits the engine tests'):
            EngineTestCommandTest.run(tmp_path, "--graphics-api", "vulkan", "--shard", "1/2")

    def test_the_check_of_the_dynamic_runtime_runs_alone_on_the_web(self, tmp_path, monkeypatch):
        ran = []
        monkeypatch.setattr(PluginLibraryCheck, "run", lambda self, api: ran.append(api) or {})
        EngineTestCommandTest.run(tmp_path, "--target", "web", "--dynamic-runtime", "--graphics-api", "webGl2")
        assert ran == ["webGl2"]
        for words in (("--dynamic-runtime",), ("--target", "web", "--dynamic-runtime", "--shard", "1/2"), ("--target", "web", "--dynamic-runtime", "--browser", "firefox")):
            with pytest.raises(UnsupportedTargetError, match='"--dynamic-runtime" runs one check of the web alone'):
                EngineTestCommandTest.run(tmp_path, *words)

    def test_the_shards_of_the_checks_of_the_web_run_each_check_once(self, tmp_path, monkeypatch):
        ran = []
        for name in (
            "error_screen",
            "wake_lock",
            "fullscreen",
            "orientation",
            "plugins",
            "editor",
            "memory",
            "screens",
            "canvas",
            "text_input",
            "gestures",
            "clipboard",
            "gamepads",
            "loading",
            "context_loss",
            "native_views",
            "audio_route",
            "calendar",
            "xr",
        ):
            monkeypatch.setattr(WebChecks, name, lambda self, api, name=name: ran.append(name) or {})
        for index in (1, 2):
            EngineTestCommandTest.run(tmp_path, "--target", "web", "--shard", f"{index}/2")
        assert ran == [
            "error_screen",
            "fullscreen",
            "plugins",
            "memory",
            "canvas",
            "gestures",
            "gamepads",
            "context_loss",
            "audio_route",
            "xr",
            "wake_lock",
            "orientation",
            "editor",
            "screens",
            "text_input",
            "clipboard",
            "loading",
            "native_views",
            "calendar",
        ]
