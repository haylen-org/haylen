import dataclasses
import functools
import io
from collections.abc import Callable
from pathlib import Path

import pytest

from haylen.content.content_tool import ContentTool
from haylen.core.engine_revision import EngineRevision
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.process import Process
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.sdk.host_tools import HostTools
from tests.support.manual_clock import ManualClock
from tests.support.tooling_fixture import ToolingFixture


class EngineRevisionTest:
    """The revision of the engine sources, which one command reads once and tells of while it takes long."""

    FILES = ("VERSION", "src/core/Engine.cpp", "include/haylen/core/Engine.hpp")

    @staticmethod
    def engine(folder: Path) -> Path:
        for name in (*EngineRevisionTest.FILES, "tests/core/EngineTests.cpp", "src/core/.DS_Store"):
            path = folder / "engine" / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(name, encoding="utf-8")
        return folder / "engine"

    @staticmethod
    def count_reads(monkeypatch: pytest.MonkeyPatch, engine: Path, clock: ManualClock | None = None, seconds: float = 0.0) -> list[str]:
        """Records every read of a file of the engine, each of which moves the clock on as a slow disk does."""
        reads: list[str] = []
        read = functools.partialmethod(EngineRevisionTest.read, engine, reads, clock or ManualClock(), seconds, Path.read_bytes)
        monkeypatch.setattr(Path, "read_bytes", read)
        return reads

    @staticmethod
    def read(path: Path, engine: Path, reads: list[str], clock: ManualClock, seconds: float, original: Callable[[Path], bytes]) -> bytes:
        if path.is_relative_to(engine):
            reads.append(path.relative_to(engine).as_posix())
            clock.now += seconds
        return original(path)

    def test_every_part_of_a_command_shares_one_read_of_the_sources(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        engine = EngineRevisionTest.engine(tmp_path)
        fixture = ToolingFixture(tmp_path)
        context = dataclasses.replace(fixture.context, engine_revision=EngineRevision(fixture.context.terminal, fixture.context.clock, engine))
        fixture.context = context
        reads = EngineRevisionTest.count_reads(monkeypatch, engine)
        pipeline = AppPipeline(context, fixture.registry())
        request = ProductRequest(fixture.app({}), "fake", Configuration.RELEASE, Configuration.RELEASE, None)

        assert pipeline.missing_architectures(request)
        assert pipeline.missing_architectures(request)
        for part in (context, dataclasses.replace(context, terminal=fixture.context.terminal)):
            with pytest.raises(HaylenError):
                HostTools.locate(part, fixture.registry(), ContentTool.TOOL)

        assert sorted(reads) == sorted(EngineRevisionTest.FILES)

    def test_a_change_of_a_source_that_reaches_an_sdk_alone_changes_the_revision(self, tmp_path: Path):
        engine = EngineRevisionTest.engine(tmp_path)
        context = ToolingFixture(tmp_path).context
        before = EngineRevision(context.terminal, context.clock, engine).read()
        (engine / "tests/core/EngineTests.cpp").write_text("changed", encoding="utf-8")
        assert EngineRevision(context.terminal, context.clock, engine).read() == before

        (engine / "src/core/Engine.cpp").write_text("changed", encoding="utf-8")
        assert EngineRevision(context.terminal, context.clock, engine).read() != before

    @pytest.mark.parametrize(("seconds", "told"), [(0.01, False), (5.0, True)])
    def test_a_read_that_takes_long_says_what_it_does(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, seconds: float, told: bool):
        engine = EngineRevisionTest.engine(tmp_path)
        output = io.StringIO()
        clock = ManualClock()
        terminal = Terminal(output, output, {}, tmp_path / "logs" / "test.log")
        context = ToolingContext(terminal, Process(terminal, clock), clock, 1, {}, engine_revision=EngineRevision(terminal, clock, engine))
        EngineRevisionTest.count_reads(monkeypatch, engine, clock, seconds)

        context.engine_revision.read()
        context.engine_revision.read()
        step = "==> Reading the 3 source files of the engine, which tell whether an installed SDK is current\n"
        assert output.getvalue() == (step if told else "")
