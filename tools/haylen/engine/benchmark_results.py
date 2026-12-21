import json
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.terminal import Terminal


class BenchmarkResults:
    """The rows that a benchmark writes into the file that `HAYLEN_BENCHMARK_RESULTS` names, one line of JSON for each row with its name, its runs, its average and percentiles in milliseconds and the columns of the benchmark, which every machine and device writes alike, so one report shows them."""

    VARIABLE = "HAYLEN_BENCHMARK_RESULTS"
    # The name of the file in the folder of the results of the test app of a device, `BenchmarkShell::kResults`.
    FILE = "benchmark-results.jsonl"
    COLUMNS = (
        Terminal.Column("Row", shrink=1),
        Terminal.Column("Average ms"),
        Terminal.Column("P50 ms"),
        Terminal.Column("P95 ms"),
        Terminal.Column("P99 ms"),
        Terminal.Column("Runs"),
    )

    @staticmethod
    def read(path: Path) -> list[dict[str, object]]:
        """The rows of a file of results, or none when the benchmark wrote no row, such as one whose device could not start."""
        if not path.is_file():
            return []
        rows = []
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
            if not line.strip():
                continue
            try:
                rows.append(json.loads(line))
            except json.JSONDecodeError as error:
                raise BuildError(f'Line {number} of the results of the benchmark in `{path}` is damaged. Run "haylen engine bench" again.') from error
        return rows

    @staticmethod
    def show(terminal: Terminal, runs: list[tuple[str, list[dict[str, object]]]]) -> None:
        """Prints the rows of each run under the title of the run, such as the graphics API it drew through, with the columns that the benchmark adds after the times."""
        extra = list(dict.fromkeys(title for _, rows in runs for row in rows for title in BenchmarkResults.columns(row)))
        columns = [*BenchmarkResults.COLUMNS, *(Terminal.Column(title) for title in extra)]
        groups = [(title, [BenchmarkResults.cells(row, extra) for row in rows]) for title, rows in runs if rows]
        if groups:
            terminal.grouped_table(columns, groups)

    @staticmethod
    def columns(row: dict[str, object]) -> dict[str, str]:
        values = row.get("columns")
        return {str(title): str(value) for title, value in values.items()} if isinstance(values, dict) else {}

    @staticmethod
    def cells(row: dict[str, object], extra: list[str]) -> list[str]:
        times = [f"{float(row.get(key, 0.0)):.4f}" for key in ("average", "p50", "p95", "p99")]
        values = BenchmarkResults.columns(row)
        return [str(row.get("name", "")), *times, str(row.get("runs", 0)), *(values.get(title, "") for title in extra)]
