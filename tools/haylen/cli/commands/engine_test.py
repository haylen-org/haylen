import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.engine.android_gpu_tests import AndroidGpuTests
from haylen.engine.android_library_tests import AndroidLibraryTests
from haylen.engine.apple_device_gpu_tests import AppleDeviceGpuTests
from haylen.engine.apple_gpu_tests import AppleGpuTests
from haylen.engine.desktop_gpu_tests import DesktopGpuTests
from haylen.engine.direct3d_shaders import Direct3DShaders
from haylen.engine.engine_tests import EngineTests
from haylen.engine.firefox_checks import FirefoxChecks
from haylen.engine.gltf_tests import GltfTests
from haylen.engine.plugin_library_check import PluginLibraryCheck
from haylen.engine.port_test import PortTest
from haylen.engine.safari_checks import SafariChecks
from haylen.engine.skipped_tests import SkippedTests
from haylen.engine.suite_shard import SuiteShard
from haylen.engine.web_checks import WebChecks
from haylen.engine.web_gpu_tests import WebGpuTests
from haylen.model.configuration import Configuration
from haylen.model.graphics_api import GraphicsApi


class EngineTestCommand(Command):
    PATH = ("engine", "test")
    HELP = 'Build and run the engine tests on this machine. With "--gpu" it runs the GPU tests on this machine, the web, Android, the Apple simulators, Mac Catalyst or Apple devices instead, with "--target web" alone the checks of the web in headless browsers, or in Firefox or in Safari of an iOS simulator with "--browser", with "--dynamic-runtime" the check of the runtime that loads plugins in a page, with "--libraries" the tests of the Android libraries of the engine, with "--engine-port" the app of the test port, with "--gltf" the proof of glTF 2.0 on its official sample models, and with "--shaders" the check of the shaders with the compiler of Direct3D.'

    DESKTOPS = ("macos", "windows", "linux")
    # The targets of the tests, with the names that the app commands and `haylen devices` use.
    TARGETS = (*DESKTOPS, "web", "android", *AppleGpuTests.SLICES, *AppleDeviceGpuTests.SLICES)
    # The browsers of the checks of the web: a headless Chrome runs every check, while a headless Firefox and Safari of an iOS simulator run the checks whose outcome their own rules decide.
    BROWSERS = ("chrome", "firefox", "safari")

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--target",
            default=Host.system(),
            choices=EngineTestCommand.TARGETS,
            help="The target that the tests build for and run on, this machine by default. The web, Android, the Apple simulators, Mac Catalyst and Apple devices run the GPU tests, and the web also its checks.",
        )
        Arguments.add_config(parser, "the build tree", Configuration.DEBUG.value, EngineTree.CONFIGURATIONS)
        Arguments.add_keep_going(parser)
        parser.add_argument("--sanitizer", choices=EngineTree.SANITIZERS, help="Build in a tree of its own with AddressSanitizer and UndefinedBehaviorSanitizer, or with ThreadSanitizer.")
        parser.add_argument(
            "--cmake-target",
            action="append",
            help='A CMake target that the engine tests build before CTest runs them, which repeats. Every target of the tree by default, both test programs, the player of this machine, the GPU tests, the benchmarks and the tools among them. With "--gpu --target android --build-only", a target of the tree of the GPU tests that builds in place of their app.',
        )
        parser.add_argument(
            "--shard",
            type=SuiteShard.parse,
            metavar="index/count",
            help='Run one of the equal parts of the engine tests of this machine or of the checks of the web with "--target web", or of the GPU tests of either or of Android with "--gpu", such as "2/4", so several machines run them side by side and together run each test once.',
        )
        parser.add_argument(
            "--gpu",
            action="store_true",
            help="Run the GPU tests, the conformance suite of the GPU devices and the images of the 2D renderer, on every device the build compiled that starts there, instead of the engine tests.",
        )
        parser.add_argument(
            "--build-only",
            action="store_true",
            help='Build the engine tests of this machine and run only those that read their build tree, before several machines run the shards of the others, with "--config", "--sanitizer" and "--cmake-target". With "--gpu", "--target" and "--config" build the GPU tests of an Apple simulator, Mac Catalyst, Android or the web and run none, such as before a Mac that several runs share takes its simulators for the tests.',
        )
        parser.add_argument(
            "--run-only",
            action="store_true",
            help='Run the engine tests of this machine that are built already, here or on a machine that handed them over, and build nothing, with "--config", "--sanitizer" and "--shard". With "--gpu" run the GPU tests of this machine, of the web or of Android so, with "--config", "--graphics-api" and "--shard", and with "--target android" also "--device".',
        )
        parser.add_argument(
            "--graphics-api",
            choices=GraphicsApi.NAMES,
            help='A graphics API, such as "vulkan", which runs the GPU tests on that device alone. With "--target web" and without "--gpu", "webGpu" or "webGl2" names the API that the pages of the checks of the web draw through. With "--gltf" it draws the sample models on that API alone.',
        )
        parser.add_argument(
            "--device",
            help='The Android device of "--target android", the only one connected or an emulator that it starts by default, the name or identifier of a simulator, a booted one or the first of the family by default, the device of "--target ios", "tvos" or "visionos", or the iOS simulator of "--browser safari". The command "haylen devices" lists them.',
        )
        parser.add_argument(
            "--browser",
            default="chrome",
            choices=EngineTestCommand.BROWSERS,
            help='The browser of the checks of the web with "--target web", a headless Chrome by default, which runs every check. A headless Firefox and Safari of the iOS simulator of "--device" run the clipboard check, whose outcome their own rules decide.',
        )
        parser.add_argument(
            "--dynamic-runtime",
            action="store_true",
            help='Run the check of the dynamic runtime of the web SDK with "--target web", whose page loads the engine part of a plugin at run time, instead of the other checks of the web. The command "haylen sdk build --target web --dynamic-runtime" builds that runtime first.',
        )
        parser.add_argument(
            "--libraries",
            action="store_true",
            help='Run the tests of the Android libraries of the engine with "--target android", those of the Java of this machine and the instrumented ones on the device of "--device" or an emulator that it starts, instead of the GPU tests.',
        )
        parser.add_argument(
            "--engine-port",
            action="store_true",
            help='Build the engine with the test port of "engine/tests/data/port", whose platform and GPU device come from outside the engine, and play its app on it, instead of the engine tests.',
        )

        parser.add_argument(
            "--gltf",
            action="store_true",
            help='Load, draw and write the official sample models of glTF 2.0 on every graphics API that starts on this machine, or on the one of "--graphics-api", compare the images of the APIs, check the written files with the official validator and lay the images out beside the official ones in a local page, instead of the engine tests. The first run downloads the samples, more than a gigabyte.',
        )

        parser.add_argument(
            "--shaders",
            action="store_true",
            help="Compile the HLSL of every shader of the engine with the compiler of Direct3D, which only Windows holds, instead of the engine tests. The shaders of 3D compile a small set of variants that still draws with each of their features. It needs no build of the engine.",
        )

        parser.add_argument(
            "--require-packages",
            action="store_true",
            help="Fail when an engine test or a GPU test skips since this machine lacks a package that it needs, such as GStreamer for the videos of Linux, for a machine that installs every one. A test that skips for a limit of its platform never fails.",
        )

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        if not arguments.require_packages:
            return self.run_tests(arguments, session)
        others = arguments.build_only or arguments.engine_port or arguments.gltf or arguments.shaders or arguments.libraries or arguments.dynamic_runtime or arguments.browser != "chrome"
        if others or (arguments.target == "web" and not arguments.gpu):
            raise UnsupportedTargetError('The option "--require-packages" looks at the engine tests and the GPU tests that skip, so it takes no option that builds alone or runs other checks.')
        result = self.run_tests(arguments, session)
        SkippedTests.require_packages(result["skipped"])
        return result

    def run_tests(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        context = session.context
        target = arguments.target
        gpu = arguments.gpu or arguments.graphics_api is not None
        if arguments.shaders:
            others = (
                gpu
                or arguments.sanitizer
                or arguments.cmake_target
                or arguments.device
                or arguments.engine_port
                or arguments.gltf
                or arguments.libraries
                or arguments.dynamic_runtime
                or arguments.shard
                or arguments.build_only
                or arguments.run_only
                or arguments.browser != "chrome"
            )
            if target != Host.system() or others:
                raise UnsupportedTargetError('The option "--shaders" checks the shaders of the engine alone on this machine, so it takes no option of the other tests.')
            return Direct3DShaders(context).run()
        # On the web `--graphics-api` names the API of the pages of the checks, and on a desktop it asks for the GPU tests, and both split into shards, as the GPU tests of Android do.
        shardable = target in ("web", *EngineTestCommand.DESKTOPS) or (target == "android" and gpu)
        if arguments.shard and (not shardable or arguments.engine_port or arguments.gltf):
            raise UnsupportedTargetError(
                'The option "--shard" splits the engine tests or the GPU tests of this machine, the checks or the GPU tests of the web, or the GPU tests of Android, so it takes neither "--engine-port", "--gltf" nor another "--target", and "--target android" only with "--gpu".'
            )
        # The engine tests of this machine build and run apart too, with the options that name their tree.
        if (arguments.build_only or arguments.run_only) and target == Host.system() and not gpu:
            return self.run_apart(arguments, context)
        if arguments.build_only:
            others = (
                arguments.graphics_api
                or (arguments.device and target != "android")
                or arguments.sanitizer
                or arguments.engine_port
                or arguments.gltf
                or arguments.libraries
                or arguments.dynamic_runtime
                or arguments.browser != "chrome"
                or (arguments.cmake_target and target != "android")
            )
            if (target not in AppleGpuTests.SLICES and target not in ("web", "android")) or not arguments.gpu or others or arguments.shard or arguments.run_only:
                raise UnsupportedTargetError(
                    'The option "--build-only" builds the engine tests of this machine, or with "--gpu", "--target" and "--config" the GPU tests of an Apple simulator, Mac Catalyst, Android or the web, so it takes no option of the tests that run, besides the "--device" of Android, whose processor the tests build for, and its "--cmake-target".'
                )
            if target == "web":
                tree = WebGpuTests(context).build(arguments.config)
            elif target == "android":
                tree = AndroidGpuTests(context).build(arguments.config, arguments.device, arguments.cmake_target or [])
            else:
                tree = AppleGpuTests(context).build(target, arguments.config)
            context.terminal.success(f"Built the GPU tests of {target}.")
            return {"tree": str(tree.folder), "target": target}
        if arguments.run_only:
            others = (
                (arguments.device and target != "android")
                or arguments.sanitizer
                or arguments.engine_port
                or arguments.gltf
                or arguments.libraries
                or arguments.dynamic_runtime
                or arguments.browser != "chrome"
            )
            if target not in ("web", "android", Host.system()) or not arguments.gpu or others:
                raise UnsupportedTargetError(
                    'The option "--run-only" runs the engine tests of this machine that are built already, or with "--gpu" the GPU tests of this machine, of the web or of Android, so with "--gpu" it takes "--config", "--graphics-api" and "--shard", the "--device" of Android, and no other option.'
                )
            if target == "android":
                return AndroidGpuTests(context).run_built(arguments.config, arguments.graphics_api, arguments.device, arguments.shard)
            if target != "web":
                return DesktopGpuTests(context).run_built(arguments.config, arguments.graphics_api, arguments.shard)
            return WebGpuTests(context).run_built(arguments.config, arguments.graphics_api, arguments.shard)
        if arguments.libraries:
            others = gpu or arguments.engine_port or arguments.sanitizer
            if target != "android" or others:
                raise UnsupportedTargetError(
                    'The option "--libraries" runs the tests of the Android libraries of the engine alone, so it takes "--target android" with "--config" and "--device", and no option of the other tests.'
                )
            return AndroidLibraryTests(context).run(arguments.config, arguments.device)
        if arguments.dynamic_runtime:
            others = arguments.gpu or arguments.engine_port or arguments.sanitizer or arguments.shard or arguments.browser != "chrome"
            if target != "web" or others:
                raise UnsupportedTargetError('The option "--dynamic-runtime" runs one check of the web alone, so it takes "--target web" with "--graphics-api", and no option of the other tests.')
            return PluginLibraryCheck(context, session.pipeline).run(arguments.graphics_api)
        if arguments.engine_port:
            if gpu or target != Host.system():
                raise UnsupportedTargetError('The option "--engine-port" builds the test port for this machine, so it takes neither "--gpu", "--graphics-api" nor "--target".')
            return PortTest(context).run(arguments.config, arguments.sanitizer)
        if arguments.gltf:
            others = arguments.gpu or arguments.sanitizer or arguments.cmake_target or arguments.device or arguments.browser != "chrome"
            if target != Host.system() or others:
                raise UnsupportedTargetError('The option "--gltf" runs the proof of glTF alone on this machine, so it takes "--config" and "--graphics-api", and no option of the other tests.')
            return GltfTests(context).run(arguments.config, arguments.graphics_api)

        # The checks of the web draw too, so on the web `--graphics-api` names the API of their pages unless `--gpu` asks for the GPU tests.
        if arguments.browser != "chrome":
            return self.run_browser(arguments, session, gpu)
        if target == "web":
            if arguments.gpu:
                return WebGpuTests(context).run(arguments.config, arguments.graphics_api, arguments.shard)
            return WebChecks(context, session.pipeline).run(arguments.graphics_api, arguments.shard)
        if target not in EngineTestCommand.DESKTOPS and not gpu:
            raise UnsupportedTargetError(f'The target "{target}" runs only the GPU tests. Add "--gpu", or name a graphics API such as "vulkan" with "--graphics-api".')
        if target == "android":
            return AndroidGpuTests(context).run(arguments.config, arguments.graphics_api, arguments.device, arguments.shard)
        if target in AppleGpuTests.SLICES:
            return AppleGpuTests(context).run(target, arguments.config, arguments.graphics_api, arguments.device)
        if target in AppleDeviceGpuTests.SLICES:
            return AppleDeviceGpuTests(context).run(target, arguments.config, arguments.graphics_api, arguments.device)

        if target != Host.system():
            raise UnsupportedTargetError(f'The tests of "{target}" run on a "{target}" machine, and this one runs "{Host.system()}".')
        if gpu:
            return DesktopGpuTests(context).run(arguments.config, arguments.sanitizer, arguments.graphics_api, arguments.shard)
        return EngineTests(context).run(arguments.config, arguments.sanitizer, arguments.cmake_target or [], arguments.shard)

    @staticmethod
    def run_apart(arguments: argparse.Namespace, context: ToolingContext) -> Mapping[str, object]:
        """Builds the engine tests of this machine without running their shards, or runs the ones that are built already."""
        others = arguments.device or arguments.engine_port or arguments.gltf or arguments.libraries or arguments.dynamic_runtime or arguments.browser != "chrome"
        if others or (arguments.build_only and (arguments.run_only or arguments.shard)) or (arguments.run_only and arguments.cmake_target):
            raise UnsupportedTargetError(
                'The engine tests of this machine take "--build-only" with "--config", "--sanitizer" and "--cmake-target", or "--run-only" with "--config", "--sanitizer" and "--shard", and no other option.'
            )
        if arguments.build_only:
            return EngineTests(context).build(arguments.config, arguments.sanitizer, arguments.cmake_target or [])
        return EngineTests(context).run_built(arguments.config, arguments.sanitizer, arguments.shard)

    @staticmethod
    def run_browser(arguments: argparse.Namespace, session: CommandSession, gpu: bool) -> Mapping[str, object]:
        """Runs the checks of the web in Firefox or in Safari, which take neither the GPU tests nor a shard, and in Firefox no simulator."""
        browser = arguments.browser
        if arguments.target != "web" or arguments.gpu or arguments.shard or arguments.sanitizer:
            raise UnsupportedTargetError(f'The option "--browser {browser}" runs the checks of the web in that browser, so it takes "--target web" and neither "--gpu", "--shard" nor "--sanitizer".')
        if browser == "firefox":
            if arguments.device is not None:
                raise UnsupportedTargetError('The checks of the web in Firefox run in a headless Firefox of this machine, so they take no "--device".')
            return FirefoxChecks(session.context, session.pipeline).run(arguments.graphics_api)
        if gpu:
            raise UnsupportedTargetError('The checks of the web in Safari draw through the first graphics API that starts in Safari, so they take no "--graphics-api".')
        return SafariChecks(session.context, session.pipeline).run(arguments.device)
