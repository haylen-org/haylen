import json

from haylen.content.empty_rules import EmptyRules
from haylen.model.app_manifest import AppManifest
from haylen.model.prepared_record import PreparedRecord
from tests.content.prepared_assets_fixture import PreparedAssetsFixture


class EmptyRulesTest:
    def test_names_each_rule_that_fits_no_file_of_the_app(self, tmp_path, monkeypatch):
        # Each rule stands with whether a note names it, by the files that its section reads.
        textures = [("ui/*.pgn", True), ("ui/*.png", False), ("ui/coin.png", False), ("@kit/*.png", False), ("@store/**", False), ("@kid/**", True)]
        models = [("models/ship.fbx", False), ("models/ship.glb", True), ("models/*.OBJ", True)]
        delivery = [("models/ship.glb", False), ("models/ship.fbx", True), ("@kit/ui/**", False), ("@kid/ui/**", True)]
        groups = [("harbor", False), ("desert", True), ("missing", False)]
        document = {
            "textures": {"rules": [{"match": pattern} for pattern, _ in textures]},
            "models": {"rules": [{"match": pattern} for pattern, _ in models]},
            "content": {"groups": "groups.json", "delivery": [{"match": pattern, "mode": "onDemand"} for pattern, _ in delivery] + [{"group": group, "mode": "onDemand"} for group, _ in groups]},
            "profiles": {"steam": {"plugins": {"store": {}}}},
            "plugins": {"kit": {}},
        }
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, document)
        kit = fixture.tooling.plugin(fixture.app, "kit", {})
        (kit / "content" / "ui").mkdir(parents=True)
        (kit / "content" / "ui" / "key.png").write_bytes(b"pixels")
        (kit / "content" / "lock.png").write_bytes(b"pixels")
        fixture.file("ui/coin.png")
        fixture.file("models/ship.fbx")
        fixture.file("groups.json", json.dumps({"groups": {"harbor": ["ui/"], "desert": [{"path": "maps/desert.tmj"}]}}).encode())
        layout = fixture.layout(plugins={"kit": kit})
        ship = layout.imported / "content/models/ship.glb"
        ship.parent.mkdir(parents=True)
        ship.write_bytes(b"glTF")
        PreparedRecord.write(PreparedRecord.file(layout.imported), {"content/models/ship.fbx": {"outputs": {"content/models/ship.glb": ""}, "replaces": []}})

        notes = EmptyRules.notes(AppManifest.load(fixture.app), layout)

        expected = [f'Item {place} of "textures.rules"' for place, (_, empty) in enumerate(textures, 1) if empty]
        expected += [f'Item {place} of "models.rules"' for place, (_, empty) in enumerate(models, 1) if empty]
        expected += [f'Item {place} of "content.delivery"' for place, (_, empty) in enumerate([*delivery, *groups], 1) if empty]
        assert [note.split(" in `")[0] for note in notes] == expected
        assert notes[0].endswith('matches no file of the app, so it changes nothing. Check its pattern "ui/*.pgn".')
        assert notes[-1].endswith('names the group "desert", which holds no file of the app, so it changes nothing. Check the paths of the group in `groups.json`.')
