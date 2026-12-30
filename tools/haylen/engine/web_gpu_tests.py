import json
from urllib.parse import urlencode

from haylen.cmake.engine_tree import EngineTree
from haylen.cmake.shader_stages import ShaderStages
from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.desktop_gpu_tests import DesktopGpuTests
from haylen.engine.headless_browser import HeadlessBrowser
from haylen.engine.served_site import ServedSite
from haylen.engine.skipped_tests import SkippedTests
from haylen.engine.suite_shard import SuiteShard
from haylen.toolchains.emscripten import Emscripten


class WebGpuTests:
    """Builds the GPU tests for the browser in a tree of their own and runs them in a page of a headless browser, whose WebGPU and WebGL2 draw through SwiftShader on a machine without a GPU for them, on every device of the build or on the one that a graphics API names. The run fails when the tests fail or do not finish in time, and when the page stops or throws at any moment, even after the tests finished."""

    DRIVER = Repository.ENGINE / "tests" / "web" / "gpu-tests.mjs"
    # The folder of the files of the page where the tests keep the images of the scenes that differ, which the driver writes into the output folder of the tree.
    PAGE_OUTPUT = "/gpu-test-output"
    PAGE = "gpu-tests.html"
    SECONDS = 1200

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, configuration: str, api: str | None, shard: SuiteShard | None) -> dict[str, object]:
        self.build(configuration)
        return self.run_built(configuration, api, shard)

    def tree(self, configuration: str) -> EngineTree:
        return EngineTree(self.context, f"web-gpu-tests-{configuration.lower()}")

    def build(self, configuration: str) -> EngineTree:
        tree = self.tree(configuration)
        tree.tree.clear_for(None)
        if not tree.is_current() or Emscripten.is_stale(tree.folder):
            self.context.terminal.step(f"Configuring the GPU tests of the web in `{Repository.shown(tree.folder)}`")
            tree.tree.configure_for_web(tree.command(configuration, "-G", "Ninja", *EngineTree.ONLY_TESTS, *ShaderStages.engine_options(tree.tree)))
        tree.build([DesktopGpuTests.TARGET], configuration)
        return tree

    def run_built(self, configuration: str, api: str | None, shard: SuiteShard | None) -> dict[str, object]:
        """Runs the tests that `build` left in the tree, or that another machine built and handed over as the folder of its programs."""
        tree = self.tree(configuration)
        if not (tree.folder / "bin" / WebGpuTests.PAGE).is_file():
            raise BuildError(
                f'The GPU tests of the web are not in `{Repository.shown(tree.folder / "bin")}`. Build them with "haylen engine test --gpu --target web --build-only", or take that folder from the machine that built them.'
            )

        output = tree.folder / "gpu-test-output"
        report = tree.folder / "gpu-test-report.json"
        results = output / SkippedTests.RESULTS
        for earlier in (report, results):
            earlier.unlink(missing_ok=True)
        browser = HeadlessBrowser(self.context, HeadlessBrowser.software_gpu(), "the GPU tests of the web")
        with ServedSite(tree.folder / "bin") as site, browser as debugging:
            tests = f'the shard "{shard.describe()}" of the GPU tests of the web' if shard else "the GPU tests of the web"
            self.context.terminal.step(f'Running {tests} on "{api}"' if api else f"Running {tests} on every device of the build")
            page = site.page("?" + urlencode(WebGpuTests.parameters(api, shard)), WebGpuTests.PAGE)
            self.context.process.run(
                [Emscripten.node(), WebGpuTests.DRIVER, str(debugging), page, str(WebGpuTests.SECONDS), output, report], stream=True, seconds=WebGpuTests.SECONDS + HeadlessBrowser.DRIVER_SECONDS
            )
        skipped = SkippedTests.read(output)
        skipped.show(self.context.terminal)
        WebGpuTests.check(json.loads(report.read_text(encoding="utf-8")), browser.last_lines)
        self.context.terminal.success("The GPU tests of the web passed.")
        return {"tree": str(tree.folder), "graphicsApi": api, "output": str(output), "shard": shard.describe() if shard else None, "skipped": skipped.describe()}

    @staticmethod
    def parameters(api: str | None, shard: SuiteShard | None) -> dict[str, str]:
        """What the address of the page names. The program of the tests counts its shards from 0 and deals its tests out one by one, so neighbors that take long land in different shards."""
        parameters = {"api": api or "", "output": WebGpuTests.PAGE_OUTPUT}
        if shard:
            parameters |= {"shards": str(shard.count), "shard": str(shard.index - 1)}
        return parameters

    @staticmethod
    def check(report: dict, browser_output: str) -> None:
        """Fails on the report of a page that stopped or threw, whether before or after the tests finished, or whose tests failed or did not finish in time, with the last lines of the output of the browser, which tell what its GPU process reported."""
        failures = report["failures"]
        status = report["status"]
        follow = " The last lines of the output of the browser follow." if browser_output else ""
        if failures:
            raise BuildError(f'The page of the GPU tests of the web stopped with "{failures[0]}", and its output above shows where.{follow}', details=browser_output)
        if status is None:
            raise BuildError(f"The GPU tests of the web did not finish within {WebGpuTests.SECONDS} seconds, and their output above shows the last test that ran.{follow}", details=browser_output)
        if status != 0:
            raise BuildError(f"The GPU tests of the web failed with the status {status}, and their output above shows which tests failed.{follow}", details=browser_output)
