import hashlib
import json
import re
import zipfile
from pathlib import Path

import pytest

from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.plugin_manifest import PluginManifest
from haylen.resolution.app_plugins import AppPlugins
from haylen.resolution.plugin_lock import PluginLock
from haylen.resolution.plugin_source import PluginSource
from tests.support.tooling_fixture import ToolingFixture


class PluginArchivesTest:
    """The plugins that an app takes from a zip archive with `archive` and `path`, pinned by their SHA-256 in `haylen.lock`, as `haylen plugin add`, `plugin update` and the builds take them, from archives that the tests write."""

    @pytest.fixture(autouse=True)
    def isolated_archives(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        """Every test unpacks its archives into its own folder."""
        monkeypatch.setattr(Repository, "PLUGIN_ARCHIVES", tmp_path / "archives")

    @staticmethod
    def archive(fixture: ToolingFixture, version: str) -> Path:
        """Writes `kit.zip` next to the app with the plugin `kit` at that version in `plugins/kit`, and returns it."""
        staging = fixture.folder / f"staging-{version}"
        plugin = fixture.plugin(staging, "kit", {})
        manifest = plugin / PluginManifest.FILE
        document = json.loads(manifest.read_text(encoding="utf-8"))
        document["version"] = version
        manifest.write_text(json.dumps(document, indent=4), encoding="utf-8")

        archive = fixture.folder / "kit.zip"
        with zipfile.ZipFile(archive, "w") as package:
            for file in sorted(path for path in plugin.rglob("*") if path.is_file()):
                package.write(file, Path("plugins/kit") / file.relative_to(plugin))
        return archive

    @staticmethod
    def version(fixture: ToolingFixture, app: Path, configuration: Configuration) -> str:
        """Returns the version of the plugin `kit` that a build of the app in that configuration takes."""
        reference = next(entry for entry in AppManifest.load(app).plugins if entry.id == "kit")
        source = PluginSource(app, PluginLock.load(app), fixture.context.process, fixture.context.terminal)
        return PluginManifest.load(source.folder(reference, configuration)).version.text

    @staticmethod
    def lock(app: Path) -> dict:
        return json.loads((app / PluginLock.FILE).read_text(encoding="utf-8"))

    def test_a_referenced_archive_is_pinned_by_its_sha256_and_builds_take_it(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        archive = PluginArchivesTest.archive(fixture, "1.0.0")
        sha256 = hashlib.sha256(archive.read_bytes()).hexdigest()
        AppPlugins(fixture.context, app).add(str(archive), None, "plugins/kit", reference=True)

        assert not (app / "plugins").exists()
        assert json.loads((app / "haylen.json").read_text(encoding="utf-8"))["plugins"] == {"kit": {"archive": "../kit.zip", "path": "plugins/kit"}}
        assert PluginArchivesTest.lock(app) == {"version": PluginLock.VERSION, "plugins": {"kit": {"archive": "../kit.zip", "sha256": sha256}}}
        assert PluginArchivesTest.version(fixture, app, Configuration.RELEASE) == "1.0.0"

    def test_an_archive_whose_bytes_differ_from_its_pin_stops_the_build_until_it_is_pinned_again(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        PluginArchivesTest.archive(fixture, "1.0.0")
        AppPlugins(fixture.context, app).add(str(fixture.folder / "kit.zip"), None, "plugins/kit", reference=True)
        Repository.PLUGIN_ARCHIVES.joinpath(PluginArchivesTest.lock(app)["plugins"]["kit"]["sha256"]).rename(tmp_path / "evicted")
        newer = PluginArchivesTest.archive(fixture, "1.1.0")

        with pytest.raises(InvalidManifestError, match=re.escape('of the plugin "kit" has the SHA-256')):
            PluginArchivesTest.version(fixture, app, Configuration.DEBUG)

        assert AppPlugins(fixture.context, app).update("kit") == {"archive": "../kit.zip", "sha256": hashlib.sha256(newer.read_bytes()).hexdigest()}
        assert PluginArchivesTest.version(fixture, app, Configuration.RELEASE) == "1.1.0"

    def test_a_release_build_refuses_an_archive_that_the_lock_does_not_pin_while_a_debug_build_takes_it(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        PluginArchivesTest.archive(fixture, "1.0.0")
        app = fixture.app({"plugins": {"kit": {"archive": "../kit.zip", "path": "plugins/kit"}}})

        with pytest.raises(InvalidManifestError, match=re.escape('which "haylen.lock" does not pin to a SHA-256')):
            PluginArchivesTest.version(fixture, app, Configuration.RELEASE)
        assert PluginArchivesTest.version(fixture, app, Configuration.DEBUG) == "1.0.0"

    def test_adding_an_archive_without_reference_copies_its_plugin(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        archive = PluginArchivesTest.archive(fixture, "1.0.0")
        AppPlugins(fixture.context, app).add(str(archive), None, "plugins/kit", reference=False)

        assert (app / "plugins" / "kit" / PluginManifest.FILE).is_file()
        assert json.loads((app / "haylen.json").read_text(encoding="utf-8"))["plugins"] == {"kit": {}}
        assert not (app / PluginLock.FILE).exists()

    @pytest.mark.parametrize(
        ("entry", "message"),
        [
            ({"archive": "http://example.com/kit.zip"}, "is no https address"),
            ({"archive": "missing.zip"}, "does not exist"),
            ({"archive": "../kit.zip", "git": "https://example.com/kit.git"}, 'never from "git" and "archive" at once'),
        ],
    )
    def test_an_archive_that_cannot_be_trusted_or_found_is_refused(self, tmp_path, entry, message):
        fixture = ToolingFixture(tmp_path)
        PluginArchivesTest.archive(fixture, "1.0.0")
        app = fixture.app({"plugins": {"kit": entry}})

        with pytest.raises(HaylenError, match=re.escape(message)):
            PluginArchivesTest.version(fixture, app, Configuration.DEBUG)

    def test_a_file_that_is_no_zip_archive_is_refused(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        (fixture.folder / "kit.zip").write_text("No archive.", encoding="utf-8")
        app = fixture.app({"plugins": {"kit": {"archive": "../kit.zip"}}})

        with pytest.raises(InvalidManifestError, match=re.escape("is no zip file")):
            PluginArchivesTest.version(fixture, app, Configuration.DEBUG)
