import re

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from tests.support.tooling_fixture import ToolingFixture


class LanguageRuntimesTest:
    @staticmethod
    def runtime(modes: list[str], entry: str = "source/tiny/main.tiny", folder: str = "source/tiny") -> dict:
        contribution = {"type": "languageRuntime", "platforms": ["fake"], "kind": "tiny", "folder": folder, "extensions": [".tiny"], "entry": entry, "modes": modes}
        return {"platforms": ["fake"], "contributions": [contribution]}

    @staticmethod
    def tiny_app(fixture: ToolingFixture, modes: list[str], entry: str = "source/tiny/main.tiny"):
        app = fixture.app({"kind": "tiny", "plugins": {"tiny": {}}})
        (app / "source" / "tiny").mkdir(parents=True)
        (app / "source" / "tiny" / "main.tiny").write_text("log Hello\n", encoding="utf-8")
        fixture.plugin(app, "tiny", LanguageRuntimesTest.runtime(modes, entry))
        return app

    def test_an_app_of_the_kind_of_a_runtime_carries_the_folder_of_its_sources(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = LanguageRuntimesTest.tiny_app(fixture, ["interpreted"])

        manifest = AppManifest.load(app)
        resolved = fixture.resolve(app)

        assert (manifest.kind, manifest.runtime, manifest.kind_name) == (AppKind.LUA, "tiny", "tiny")
        assert [contribution.field("kind") for contribution in resolved.primary.of_type("languageRuntime")] == ["tiny"]
        assert "source/tiny/main.tiny" in resolved.package.files()
        assert resolved.primary.describe()["kind"] == "tiny"

    def test_an_app_of_a_kind_that_no_plugin_runs_fails(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"kind": "csharp"})

        with pytest.raises(InvalidManifestError, match=re.escape('is "csharp", which no plugin of the app runs.')):
            fixture.resolve(app)

    def test_an_entry_outside_the_folder_of_the_runtime_fails(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = LanguageRuntimesTest.tiny_app(fixture, ["interpreted"], entry="source/main.tiny")

        with pytest.raises(InvalidManifestError, match=re.escape('starts "source/main.tiny", which lies outside its folder "source/tiny".')):
            fixture.resolve(app)

    def test_a_folder_of_sources_outside_the_source_of_the_app_fails(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = LanguageRuntimesTest.tiny_app(fixture, ["interpreted"])
        fixture.plugin(app, "tiny", LanguageRuntimesTest.runtime(["interpreted"], entry="scripts/main.tiny", folder="scripts"))

        with pytest.raises(UnsupportedTargetError, match=re.escape('The key "folder" has the value "scripts"')):
            fixture.resolve(app)

    def test_a_runtime_that_only_compiles_as_it_runs_needs_executable_memory(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = LanguageRuntimesTest.tiny_app(fixture, ["justInTime"])

        with pytest.raises(UnsupportedTargetError, match=re.escape('only compiles the code of an app as it runs, which "fake" does not allow')):
            fixture.resolve(app)

        allowing = ToolingFixture(tmp_path / "allowing")
        allowing.sdk(capabilities=("dynamicLibraries", "executableMemory"))
        assert allowing.resolve(LanguageRuntimesTest.tiny_app(allowing, ["justInTime"])).primary.of_type("languageRuntime")

    def test_a_runtime_that_also_interprets_runs_without_executable_memory(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = LanguageRuntimesTest.tiny_app(fixture, ["justInTime", "interpreted"])

        assert fixture.resolve(app).primary.of_type("languageRuntime")

    def test_the_kinds_of_the_program_and_names_that_are_no_kind_are_refused(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = LanguageRuntimesTest.tiny_app(fixture, ["interpreted"])
        fixture.plugin(app, "tiny", {"platforms": ["fake"], "contributions": [{**LanguageRuntimesTest.runtime(["interpreted"])["contributions"][0], "kind": "lua"}]})
        with pytest.raises(UnsupportedTargetError):
            fixture.resolve(app)

        broken = fixture.app({"kind": "C#"}, "broken")
        with pytest.raises(InvalidManifestError):
            AppManifest.load(broken)
