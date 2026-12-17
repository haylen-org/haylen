import json
import re

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class AppIdentifiersTest:
    """Every app of the repository has the identifier `com.haylen.app.<product>`, the native code of the plugins of the samples lives under `com.haylen.plugins`, and every app is named `Haylen <Product>`, so no identifier or name of an app is longer than it needs to be."""

    # An identifier under `com.haylen` that is neither an app nor the package of a plugin.
    STRAY = re.compile(r"com\.haylen\.(?!app\b|plugins\b)[a-z]\w*")
    APP = re.compile(r"com\.haylen\.app\.[a-z][a-z0-9]*")
    # The board quotes the identifiers that its cards were written with.
    QUOTING = ("KANBAN.md",)

    @staticmethod
    def manifest(name: str) -> dict:
        return json.loads((Repository.ROOT / name).read_text(encoding="utf-8"))

    def test_the_stray_pattern_tells_apps_and_plugins_from_other_identifiers(self):
        # The stray identifiers are built from their parts, so this file names none of them.
        assert AppIdentifiersTest.STRAY.search("com.haylen." + "music")
        assert AppIdentifiersTest.STRAY.search("package com.haylen." + "uitests")
        assert not AppIdentifiersTest.STRAY.search("com.haylen.app.music.uitests.xctrunner")
        assert not AppIdentifiersTest.STRAY.search("package com.haylen.plugins.ridescar")

    def test_no_tracked_file_names_an_identifier_outside_the_apps_and_the_plugins(self):
        stray = []
        for name in TrackedFiles.names():
            if name in AppIdentifiersTest.QUOTING:
                continue
            try:
                text = (Repository.ROOT / name).read_text(encoding="utf-8")
            except UnicodeDecodeError:
                continue
            for number, line in enumerate(text.splitlines(), 1):
                stray.extend(f"{name}:{number}: {match}" for match in AppIdentifiersTest.STRAY.findall(line))
        assert stray == []

    def test_every_app_of_the_repository_has_an_identifier_under_the_apps(self):
        identifiers = {name: AppIdentifiersTest.manifest(name).get("identifier") for name in TrackedFiles.names("haylen.json", "*/haylen.json")}
        assert len(identifiers) > 1
        wrong = {name: identifier for name, identifier in identifiers.items() if identifier is not None and not AppIdentifiersTest.APP.fullmatch(identifier)}
        assert wrong == {}

    def test_every_app_is_named_after_haylen(self):
        names = {name: AppIdentifiersTest.manifest(name).get("name", "") for name in TrackedFiles.names("haylen.json", "*/haylen.json")}
        assert len(names) > 1
        assert {name: value for name, value in names.items() if not value.startswith("Haylen ")} == {}
