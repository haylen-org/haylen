from collections.abc import Callable
from pathlib import Path

import pytest

from haylen.development.source_import import SourceImport
from haylen.model.package_layout import PackageLayout
from tests.support.manual_clock import ManualClock


class SourceImportTest:
    """An import step of the watcher, over files that a test saves at each moment at which a person may save them."""

    class Step:
        """A step over files whose stamp a test moves, which records the stamps of its runs and saves the files again while it settles or runs when the test asks."""

        def __init__(self) -> None:
            self.stamp = "first"
            self.runs: list[str] = []
            self.settling: Callable[[], None] | None = None
            self.running: Callable[[], None] | None = None
            self.clock = ManualClock()
            self.clock.sleep = self.sleep
            self.step = SourceImport(self.clock, self.read, self.work)

        def read(self, layout: PackageLayout) -> str:
            return self.stamp

        def sleep(self, seconds: float) -> None:
            assert seconds == SourceImport.SETTLE_SECONDS
            if self.settling is not None:
                self.settling()

        def work(self) -> bool:
            self.runs.append(self.stamp)
            if self.running is not None:
                self.running()
            return True

        def save(self, stamp: str) -> None:
            self.stamp = stamp

        def fail(self) -> None:
            raise FileNotFoundError(self.stamp)

        def lose(self) -> None:
            self.save("lost")
            self.fail()

        def update(self) -> bool:
            return self.step.update(PackageLayout.of(Path("app"), {}, True))

    def test_the_first_pass_runs_the_step_and_a_later_one_runs_it_only_for_a_change(self):
        step = SourceImportTest.Step()
        assert step.update()
        assert not step.update()
        step.save("second")
        assert step.update()
        assert step.runs == ["first", "second"]

    def test_files_that_are_still_being_written_wait_for_a_later_pass(self):
        step = SourceImportTest.Step()
        step.settling = lambda: step.save("whole")
        assert not step.update()
        assert step.runs == []
        assert step.update()
        assert step.runs == ["whole"]

    def test_a_file_that_is_saved_while_the_step_runs_runs_it_again(self):
        step = SourceImportTest.Step()
        step.running = lambda: step.save("saved")
        step.update()
        step.running = None
        assert step.update()
        assert not step.update()
        assert step.runs == ["first", "saved"]

    def test_a_file_that_goes_away_while_the_step_reads_it_runs_the_step_again(self):
        step = SourceImportTest.Step()
        step.running = step.lose
        assert not step.update()
        step.running = None
        assert step.update()
        assert step.runs == ["first", "lost"]

    def test_a_missing_file_that_no_save_explains_is_a_failure(self):
        step = SourceImportTest.Step()
        step.running = step.fail
        with pytest.raises(FileNotFoundError):
            step.update()
