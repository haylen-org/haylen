import json
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.host import Host
from haylen.engine.deliverables import Deliverables
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.configuration import Configuration
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.platforms.desktop.desktop_backend import DesktopBackend
from haylen.platforms.player.player_backend import PlayerBackend
from tests.support.recorded_commands import RecordedCommands


class DeliverablesTest:
    """The build of everything that ships: the parts it finds, what it leaves out after a failure and the SDK that its apps take."""

    @staticmethod
    def deliverables(folder: Path, monkeypatch: pytest.MonkeyPatch) -> tuple[Deliverables, RecordedCommands]:
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        monkeypatch.setattr(Deliverables, "SAMPLES", folder / "samples")
        for name, kind in (("cpp/engine-room", "cpp"), ("games/plain", "lua"), ("lab", "lua")):
            app = folder / "samples" / name
            app.mkdir(parents=True)
            sources = {}
            if kind == "cpp":
                sources = {"cpp": {"sources": ["src/App.cpp"]}}
                (app / "src").mkdir()
                (app / "src" / "App.cpp").touch()
            (app / "haylen.json").write_text(json.dumps({"name": "App", "kind": kind, **sources}), encoding="utf-8")
        (folder / "samples" / "lab" / "plugins" / "probe" / "engine").mkdir(parents=True)

        recorded = RecordedCommands(folder)
        registry = BackendRegistry(recorded.context, [("desktop", lambda: DesktopBackend), ("player", lambda: PlayerBackend)], [])
        return Deliverables(recorded.context, registry, Configuration.RELEASE), recorded

    def test_a_part_that_fails_leaves_out_only_what_needs_it_and_the_command_names_it(self, tmp_path, monkeypatch):
        deliverables, recorded = self.deliverables(tmp_path, monkeypatch)
        built = []

        def build_sdk(target: str) -> None:
            built.append(f"SDK of {target}")
            if target == "web":
                raise BuildError("The web did not compile.", details="Page.cpp:7: error")

        monkeypatch.setattr(deliverables, "build_engine", lambda: built.append("engine"))
        monkeypatch.setattr(deliverables, "build_sdk", build_sdk)
        monkeypatch.setattr(deliverables, "build_consumers", lambda: built.append("consumers"))
        monkeypatch.setattr(deliverables, "build_app", lambda folder, target: built.append(f"{folder.name} on {target}"))

        with pytest.raises(BuildError) as failure:
            deliverables.run()

        assert built == ["engine", "SDK of linux", "SDK of player", "SDK of web", "consumers", "engine-room on linux", "lab on player"]
        assert failure.value.message.startswith('2 of the 8 parts did not build: "SDK of web", "') and "engine-room on web" in failure.value.message
        output = recorded.output.getvalue()
        assert "Page.cpp:7: error" in output
        assert "Left out" in output

    def test_every_app_takes_the_engine_in_the_configuration_of_the_sdk_and_builds_none(self, tmp_path, monkeypatch):
        deliverables, _ = self.deliverables(tmp_path, monkeypatch)

        def resolve(pipeline, request, *, build_sdk):
            assert request.engine_configuration is Configuration.RELEASE
            assert not build_sdk
            raise BuildError("The request is what the test reads.")

        monkeypatch.setattr(AppPipeline, "resolve", resolve)
        with pytest.raises(BuildError, match="The request is what the test reads"):
            deliverables.build_app(tmp_path / "samples" / "lab", "player")
