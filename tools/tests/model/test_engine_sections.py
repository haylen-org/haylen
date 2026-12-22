from haylen.model.app_manifest import AppManifest
from haylen.model.engine_sections import EngineSections
from tests.support.tooling_fixture import ToolingFixture


class EngineSectionsTest:
    def test_gives_every_key_its_origin(self, tmp_path):
        app = AppManifest.load(ToolingFixture(tmp_path).app({"physics3d": {"gravity": [0, -1.62, 0]}, "graphics3d": {"antialiasing": None}}))

        values = EngineSections.values(app)

        assert values["physics3d.gravity"].value == [0, -1.62, 0]
        assert values["physics3d.gravity"].origin == f'{app.origin} at "physics3d.gravity"'
        assert values["graphics3d.antialiasing"].origin == f'{app.origin} at "graphics3d.antialiasing"'
        assert values["physics3d.velocitySteps"].origin == EngineSections.DEFAULT_ORIGIN
        assert "xr.referenceSpace" in values
