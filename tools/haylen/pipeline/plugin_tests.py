from dataclasses import dataclass
from pathlib import Path

from haylen.contract.contract_description import ContractDescription
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.plugin_manifest import PluginManifest
from haylen.native.desktop_project_options import DesktopProjectOptions
from haylen.native.library_build import LibraryBuild
from haylen.native.prefix_maps import PrefixMaps
from haylen.sdk.release_sdks import ReleaseSdks


@dataclass(frozen=True)
class PluginTests:
    """Builds the tests of a plugin, the CMake project of its folder `tests`, against the desktop SDK of this machine in its Release configuration and runs them there, for `haylen plugin test`. The project adds the engine part of the plugin and links the test kit `haylen::test`, whose fakes of the services of the contract stand in for the engine, whose harness runs the part through its definition and whose GoogleTest runs the tests, so the tests of a plugin need no engine, no window and no device. The program prints its results, which the developer reads."""

    context: ToolingContext
    registry: BackendRegistry

    @dataclass(frozen=True)
    class Result:
        id: str
        program: Path

    FOLDER = "tests"
    # The target whose SDK the tests build against, the desktop player of this machine.
    TARGET = "player"
    # The longest that the tests of a plugin run before the command stops them.
    RUN_SECONDS = 1800

    @staticmethod
    def program_name(identifier: str) -> str:
        """The CMake target of the tests of a plugin, which the template names after the id of the plugin."""
        return f"haylen-plugin-{identifier}-tests"

    def run(self, folder: Path) -> PluginTests.Result:
        manifest = PluginManifest.load(folder)
        problem = manifest.contract_problem(ContractDescription.recorded_version(Repository.ENGINE / "contract"))
        if problem is not None:
            raise InvalidManifestError(problem, origin=manifest.origin)
        tests = manifest.folder / PluginTests.FOLDER
        if not (tests / "CMakeLists.txt").is_file():
            raise InvalidManifestError(
                f'The plugin "{manifest.id}" has no tests, since its folder `{PluginTests.FOLDER}` holds no "CMakeLists.txt". Add the CMake project of its tests there, as "haylen plugin new" writes it.',
                origin=manifest.origin,
            )

        ((target, sdk),) = ReleaseSdks(self.context, self.registry).of(PluginTests.TARGET, (Host.architecture(),))
        work = Repository.BUILD / "plugins" / manifest.id / "tests"
        maps = PrefixMaps.of_plugin(sdk.manifest.folder, manifest.folder, manifest.id, work)
        options, linux = DesktopProjectOptions.of(self.context, target, sdk, maps, work)
        name = PluginTests.program_name(manifest.id)
        output = LibraryBuild.build(self.context, tests, name, f'the tests of the plugin "{manifest.id}"', work, options, static=True, linux=linux)
        program = output / Host.executable(name)
        if not program.is_file():
            raise BuildError(f'The project `{Repository.shown(tests)}` of the tests of the plugin "{manifest.id}" builds no program "{name}". Name the executable of its tests "{name}".')

        self.context.terminal.step(f'Running the tests of the plugin "{manifest.id}"')
        code = self.context.process.stream([program], cwd=tests, seconds=PluginTests.RUN_SECONDS)
        if code != 0:
            raise BuildError(f'The tests of the plugin "{manifest.id}" failed with exit code {code}, and their output above shows which.')
        return PluginTests.Result(manifest.id, program)
