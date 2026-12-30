from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.skipped_tests import SkippedTests
from haylen.engine.suite_shard import SuiteShard
from haylen.toolchains.build_tools import BuildTools


class EngineTests:
    """Builds the engine tests in the tree of this machine for a configuration and a sanitizer, the program of the tests of the core and the program of the tests of the Lua layer, and runs every test of both, or one shard of them, through CTest, which prints their results. By default it builds every target of the tree first, the player of this machine with the runtime of its platform, the GPU tests, the benchmarks and the tools among them, so a change that breaks any of them fails the tests without a window opening. One machine also builds the programs once for several, which then run their shards."""

    TARGETS = ("haylen-tests", "haylen-lua-tests")
    # The tests that read the objects and the build files of their tree, which never leave the machine that built it.
    TREE_TESTS = r"^(LinkJobsTest|ObjectPathsTest)(\.|$)"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, configuration: str, sanitizer: str | None, targets: list[str], shard: SuiteShard | None) -> dict[str, object]:
        return self.run_tests(self.build_tree(configuration, sanitizer, targets), configuration, sanitizer, shard)

    def build(self, configuration: str, sanitizer: str | None, targets: list[str]) -> dict[str, object]:
        """Builds the tests and runs only those that read the tree, which no other machine can run."""
        tree = self.build_tree(configuration, sanitizer, targets)
        self.context.terminal.step("Running the engine tests that read their build tree")
        self.context.process.run([*self.ctest(tree, configuration), "--tests-regex", EngineTests.TREE_TESTS], stream=True)
        self.context.terminal.success("Built the engine tests.")
        return {"tree": str(tree.folder), "configuration": configuration, "sanitizer": sanitizer}

    def run_built(self, configuration: str, sanitizer: str | None, shard: SuiteShard | None) -> dict[str, object]:
        """Runs the tests that a build left in the tree, or that another machine built and handed over with the files that CTest and the programs read, besides those that read the tree itself."""
        tree = EngineTree(self.context, EngineTree.host_name(configuration, sanitizer))
        if any(not tree.binary(program).is_file() for program in EngineTests.TARGETS):
            raise BuildError(
                f'The engine tests are not in `{Repository.shown(tree.folder / "bin")}`. Build them with "haylen engine test --build-only" and the same "--config" and "--sanitizer", or take them from the machine that built them.'
            )
        return self.run_tests(tree, configuration, sanitizer, shard, "--exclude-regex", EngineTests.TREE_TESTS)

    def build_tree(self, configuration: str, sanitizer: str | None, targets: list[str]) -> EngineTree:
        tree = EngineTree(self.context, EngineTree.host_name(configuration, sanitizer))
        tree.ensure(tree.command(configuration, *EngineTree.host_options(sanitizer)))
        tree.build(targets, configuration)
        return tree

    def ctest(self, tree: EngineTree, configuration: str) -> list[object]:
        return [BuildTools.CTEST.require(), "--test-dir", tree.folder, "-C", configuration, "--output-on-failure", "--parallel", str(self.context.jobs)]

    def run_tests(self, tree: EngineTree, configuration: str, sanitizer: str | None, shard: SuiteShard | None, *selection: str) -> dict[str, object]:
        command = [*self.ctest(tree, configuration), *selection]
        if shard is None:
            self.context.terminal.step("Running the engine tests")
        else:
            self.context.terminal.step(f'Running the shard "{shard.describe()}" of the engine tests')
            command += shard.ctest_arguments()
        skipped = SkippedTests.run(self.context, command, dict(self.context.environment))
        self.context.terminal.success("The engine tests passed.")
        return {"tree": str(tree.folder), "configuration": configuration, "sanitizer": sanitizer, "shard": shard.describe() if shard else None, "skipped": skipped.describe()}
