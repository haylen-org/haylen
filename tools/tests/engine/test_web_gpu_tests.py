import pytest

from haylen.core.errors.build_error import BuildError
from haylen.engine.web_gpu_tests import WebGpuTests


class WebGpuTestsTest:
    STOP = "The GPU tests stopped: Aborted(Assertion failed: native function `strerror` called after runtime exit (use NO_EXIT_RUNTIME to keep it alive after main() exits))"

    def test_a_page_that_stops_after_the_tests_finished_fails_the_run(self):
        with pytest.raises(BuildError, match="The page of the GPU tests of the web stopped with") as error:
            WebGpuTests.check({"status": 0, "failures": [WebGpuTestsTest.STOP, WebGpuTestsTest.STOP]}, "")
        assert "called after runtime exit" in str(error.value)
