import functools
import json
from pathlib import Path
from typing import ClassVar

from haylen.engine.benchmark_runs import BenchmarkRuns
from tests.support.recorded_commands import RecordedCommands


class BenchmarkRunsTest:
    ROW: ClassVar[dict[str, object]] = {"name": "1000 bodies", "average": 1.5, "p50": 1.25, "p95": 2.0, "p99": 3.0, "runs": 40, "columns": {"Draws": "12"}}

    @staticmethod
    def launch(codes: dict[str, int], api: str, results: Path) -> int:
        if codes[api] == 0:
            results.write_text(json.dumps(BenchmarkRunsTest.ROW) + "\n", encoding="utf-8")
        return codes[api]

    def test_the_runs_show_the_rows_of_every_api_and_go_past_one_that_cannot_start(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        launch = functools.partial(BenchmarkRunsTest.launch, {"metal": 0, "vulkan": BenchmarkRuns.UNAVAILABLE})

        result = BenchmarkRuns(recorded.context, "physics2d", "on this machine").run(["metal", "vulkan"], tmp_path / "benchmark", launch)

        assert result == {"suite": "physics2d", "graphicsApis": ["metal"], "results": [{"graphicsApi": "metal", "rows": [BenchmarkRunsTest.ROW]}]}
        lines = recorded.output.getvalue().splitlines()
        assert "  1000 bodies  1.5000      1.2500  2.0000  3.0000  40    12" in lines
        assert lines[-4:] == [
            'Results of the "physics2d" benchmark on this machine  2',
            "  Graphics API  Result",
            "  metal         ✓ Ran",
            "  vulkan        ○ Cannot start here",
        ]
