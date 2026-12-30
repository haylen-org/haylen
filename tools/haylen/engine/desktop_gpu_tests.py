from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.skipped_tests import SkippedTests
from haylen.engine.suite_shard import SuiteShard
from haylen.toolchains.software_adapter import SoftwareAdapter


class DesktopGpuTests:
    """Builds and runs the GPU tests on this machine: the conformance suite of the GPU devices and the images of the 2D renderer, on every device that the tree compiled and that starts here, or on the one that a graphics API names."""

    TARGET = "haylen-gpu-tests"
    # The variable through which the GPU tests take the one device to run on.
    API_VARIABLE = "HAYLEN_TEST_GRAPHICS_API"
    # The variables that ask the tests for the software adapter and name the library of the pinned one to them.
    SOFTWARE_VARIABLE = "HAYLEN_TEST_GPU_SOFTWARE"
    SOFTWARE_LIBRARY_VARIABLE = "HAYLEN_TEST_GPU_SOFTWARE_LIBRARY"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, configuration: str, sanitizer: str | None, api: str | None, shard: SuiteShard | None) -> dict[str, object]:
        tree = EngineTree(self.context, EngineTree.host_name(configuration, sanitizer))
        tree.ensure(tree.command(configuration, *EngineTree.host_options(sanitizer)))
        tree.build([DesktopGpuTests.TARGET], configuration)
        return self.run_program(tree, api, shard)

    def run_built(self, configuration: str, api: str | None, shard: SuiteShard | None) -> dict[str, object]:
        """Runs the program that a build left in the tree, or that another machine built and handed over with its paths file and the shader packages of the tree."""
        tree = EngineTree(self.context, EngineTree.host_name(configuration))
        program = tree.binary(DesktopGpuTests.TARGET)
        if not program.is_file():
            raise BuildError(
                f'The GPU tests are not in `{Repository.shown(program.parent)}`. Build them with "haylen engine build --cmake-target {DesktopGpuTests.TARGET}", or take them from the machine that built them.'
            )
        return self.run_program(tree, api, shard)

    def run_program(self, tree: EngineTree, api: str | None, shard: SuiteShard | None) -> dict[str, object]:
        env = dict(self.context.environment)
        if api:
            env[DesktopGpuTests.API_VARIABLE] = api
        if Host.system() == "windows" and env.get(DesktopGpuTests.SOFTWARE_VARIABLE) == "1":
            env[DesktopGpuTests.SOFTWARE_LIBRARY_VARIABLE] = str(SoftwareAdapter.path(self.context))
        if shard:
            env |= shard.google_test_variables()

        tests = f'the shard "{shard.describe()}" of the GPU tests' if shard else "the GPU tests"
        self.context.terminal.step(f'Running {tests} on "{api}"' if api else f"Running {tests} on every device of the build")
        skipped = SkippedTests.run(self.context, [tree.binary(DesktopGpuTests.TARGET)], env, Repository.ENGINE / "tests")
        self.context.terminal.success("The GPU tests passed.")
        return {"tree": str(tree.folder), "graphicsApi": api, "shard": shard.describe() if shard else None, "skipped": skipped.describe()}
