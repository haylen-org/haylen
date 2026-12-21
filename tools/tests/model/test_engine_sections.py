import re

from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.model.app_manifest import AppManifest
from haylen.model.engine_sections import EngineSections
from tests.support.tooling_fixture import ToolingFixture


class EngineSectionsTest:
    def test_gives_every_key_its_origin(self, tmp_path):
        app = AppManifest.load(ToolingFixture(tmp_path).app({"physics3d": {"gravity": [0, -1.62, 0]}, "graphics3d": {"antialiasing": None}, "modules": ["physics3d"]}))

        values = EngineSections.values(app)

        assert values["physics3d.gravity"].value == [0, -1.62, 0]
        assert values["physics3d.gravity"].origin == f'{app.origin} at "physics3d.gravity"'
        assert values["graphics3d.antialiasing"].origin == f'{app.origin} at "graphics3d.antialiasing"'
        assert values["physics3d.velocitySteps"].origin == EngineSections.DEFAULT_ORIGIN
        assert values["modules"].value == ["physics3d"]
        assert "xr.referenceSpace" in values

    def test_the_modules_of_the_schema_are_the_modules_of_the_engine(self):
        source = (Repository.ENGINE / "src" / "plugins" / "BuiltInPlugins.hpp").read_text(encoding="utf-8")
        found = re.search(r"kModules\{([^}]*)\}", source)
        assert found, "The file BuiltInPlugins.hpp defines no BuiltInPlugins::kModules."

        engine = re.findall(r'"([a-z0-9]+)"', found.group(1))
        schema = SchemaValidator.read("haylen.schema.json")["properties"]["modules"]["items"]["enum"]
        assert schema == engine
