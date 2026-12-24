import json
import shlex
import zipfile
from typing import ClassVar

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.engine.device_farm_benchmarks import DeviceFarmBenchmarks
from tests.support.recorded_commands import RecordedCommands


class DeviceFarmBenchmarksTest:
    ROW: ClassVar[dict[str, object]] = {"name": "Mixed 10000 nodes", "average": 4.0, "p50": 3.5, "p95": 6.0, "p99": 7.0, "runs": 60}

    @staticmethod
    def keep(folder, files: dict[str, str]) -> None:
        """Writes the archive of the files that Device Farm keeps of a job."""
        folder.mkdir(parents=True)
        with zipfile.ZipFile(folder / DeviceFarmBenchmarks.KEPT, "w") as archive:
            for name, text in files.items():
                archive.writestr(f"Host_Machine_Files/$DEVICEFARM_LOG_DIR/{name}", text)

    def test_the_report_of_a_phone_reads_the_rows_and_status_of_each_api_from_the_kept_files(self, tmp_path):
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path)})
        files = {"vulkan/benchmark-status": "0\n", "vulkan/benchmark-results.jsonl": json.dumps(DeviceFarmBenchmarksTest.ROW) + "\n", "openGlEs/benchmark-status": "3\n"}
        DeviceFarmBenchmarksTest.keep(tmp_path / "jobs" / "google-pixel-9", files)

        statuses = DeviceFarmBenchmarks.android_statuses("Google Pixel 9", tmp_path / "jobs" / "google-pixel-9", ["vulkan", "openGlEs"])
        report = DeviceFarmBenchmarks(recorded.context).report("Google Pixel 9", tmp_path / "jobs", "nodes2d", statuses)

        assert report["device"] == "Google Pixel 9"
        assert report["graphicsApis"] == ["vulkan"]
        assert report["results"] == [{"graphicsApi": "vulkan", "rows": [DeviceFarmBenchmarksTest.ROW]}]

    def test_a_phone_whose_benchmark_failed_names_its_exit_code(self, tmp_path):
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path)})
        DeviceFarmBenchmarksTest.keep(tmp_path / "jobs" / "google-pixel-9", {"Default/benchmark-status": "1\n"})

        statuses = DeviceFarmBenchmarks.android_statuses("Google Pixel 9", tmp_path / "jobs" / "google-pixel-9", [None])
        with pytest.raises(BuildError, match='failed with exit code 1 on "Google Pixel 9"'):
            DeviceFarmBenchmarks(recorded.context).report("Google Pixel 9", tmp_path / "jobs", "core", statuses)

    def test_the_rows_of_an_iphone_come_from_the_lines_that_its_test_printed_into_its_log(self, tmp_path):
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path)})
        log = tmp_path / "jobs" / "apple-iphone-16" / "tests" / "testbenchmark" / "xctest-log.txt"
        log.parent.mkdir(parents=True)
        row = json.dumps(DeviceFarmBenchmarksTest.ROW)
        log.write_text(f"Test Case started.\n12:00:01 haylen-benchmark-row 0 {row}\n12:00:01 haylen-benchmark-status 0 0\n", encoding="utf-8")

        statuses = DeviceFarmBenchmarks.ios_statuses("Apple iPhone 16", tmp_path / "jobs" / "apple-iphone-16", [None])
        report = DeviceFarmBenchmarks(recorded.context).report("Apple iPhone 16", tmp_path / "jobs", "nodes2d", statuses)

        assert report["results"] == [{"graphicsApi": None, "rows": [DeviceFarmBenchmarksTest.ROW]}]

    def test_the_specification_runs_each_api_and_keeps_its_files(self):
        specification = DeviceFarmBenchmarks.specification("physics2d", "haylen-physics2d-benchmark", ["vulkan", "openGlEs"], ["--threads", "1,4"], drawing=True)

        assert '"mkdir -p $DEVICEFARM_LOG_DIR/vulkan"' in specification
        # The shell of the host and the shell of the phone each take one layer of quotes, and `am` splits the array at the commas without a backslash.
        starts = [shlex.split(shlex.split(json.loads(line.strip().removeprefix("- ")))[-1]) for line in specification.splitlines() if "am start" in line]
        assert [start[-1] for start in starts] == [r"--graphics-api,vulkan,--threads,1\,4", r"--graphics-api,openGlEs,--threads,1\,4"]
        assert specification.endswith("artifacts:\n  - $DEVICEFARM_LOG_DIR\n")
