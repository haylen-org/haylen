import re

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.host import Host
from haylen.model.build_product import BuildProduct
from haylen.model.package_request import PackageRequest
from haylen.model.preparation_state import PreparationState
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_component import ProductComponent
from haylen.model.product_folders import ProductFolders
from haylen.pipeline.tool_steps import ToolSteps
from tests.support.fake_extension import FakeExtension
from tests.support.tooling_fixture import ToolingFixture


@pytest.mark.skipif(Host.system() == "windows", reason="Windows starts no script by the interpreter that its first line names, which the extension of the tests is.")
class ToolStepsTest:
    """The steps of the pipeline that tool extensions run: the package steps, the package format and the signer of a format of a plugin, the reports, and a format that a plugin does not work in."""

    # An extension that records every task it runs in the product and answers each kind.
    SCRIPT = """
import json, pathlib, sys
start = json.loads(sys.stdin.readline())
kind, request = start["kind"], start["request"]
result = {}
if kind == "packageStep":
    (pathlib.Path(request["product"]) / "catalog.json").write_text(request["format"])
elif kind == "packageFormat":
    (pathlib.Path(request["output"]) / "app.pak").write_text("package")
    if (pathlib.Path(request["product"]) / "damaged").exists():
        sys.exit(3)
    result = {"files": ["app.pak"]}
elif kind == "buildStep":
    folder = pathlib.Path(request["executable"]).parent if "executable" in request else pathlib.Path(request["product"])
    (folder / "store-library").touch()
elif kind == "signer":
    with open(request["file"], "a") as file:
        file.write(" signed")
elif kind == "report":
    result = {"title": "Sizes", "rows": [{"name": "maps", "value": "12 KB"}]}
print(json.dumps({"message": "result", "result": result}), flush=True)
"""

    def steps(self, tmp_path, formats: list[str] | None = None) -> ToolSteps:
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"store": {}}})
        fields = {"kinds": ["buildStep", "packageStep", "packageFormat", "signer", "report"], "formats": ["pak"]}
        contributions = [{"type": "packageFormats", "platforms": ["fake"], "formats": formats}] if formats is not None else []
        FakeExtension.add(fixture, app, "store", fields, ToolStepsTest.SCRIPT, contributions=contributions)
        return ToolSteps(fixture.context, fixture.resolve(app))

    @pytest.mark.parametrize(("kind", "path", "library"), [("executable", "lib/game/game", "lib/game/store-library"), ("package", "", "store-library")])
    def test_a_build_step_learns_the_executable_that_the_app_loads_its_libraries_beside(self, tmp_path, kind, path, library):
        steps = self.steps(tmp_path)
        folders = ProductFolders(tmp_path / "product")
        (folders.products / "lib" / "game").mkdir(parents=True)
        state = PreparationState("", "fake", "", "", "", None, "", "", {})
        component = ProductComponent(target=steps.product.primary.target, path=folders.products / path, kind=kind)
        prepared = PreparedProject(steps.product, folders, folders.project, "fake", state, False)
        steps.build(BuildProduct(prepared=prepared, path=folders.products, kind="app", components=(component,), auxiliary=()))
        assert (folders.products / library).is_file()

    def test_a_format_of_a_plugin_packages_and_signs_the_product_after_its_package_steps(self, tmp_path):
        steps = self.steps(tmp_path)
        product = tmp_path / "product"
        product.mkdir()
        output = tmp_path / "dist"
        output.mkdir()
        assert steps.formats() == ("pak",)
        files = steps.package(product, PackageRequest("pak", output, {}))
        steps.sign(files, "pak")
        assert files == (str(output / "app.pak"),)
        assert (output / "app.pak").read_text(encoding="utf-8") == "package signed"
        assert (product / "catalog.json").read_text(encoding="utf-8") == "pak"
        assert steps.package(product, PackageRequest("installer", output, {})) is None
        assert steps.reports() == [{"title": "Sizes", "rows": [{"name": "maps", "value": "12 KB"}]}]

    def test_a_format_that_fails_leaves_the_package_of_the_last_run(self, tmp_path):
        steps = self.steps(tmp_path)
        product = tmp_path / "product"
        product.mkdir()
        (product / "damaged").touch()
        output = tmp_path / "dist"
        output.mkdir()
        (output / "app.pak").write_text("last", encoding="utf-8")
        with pytest.raises(BuildError, match=re.escape("ended with exit code 3 before it wrote a result or a failure.")):
            steps.package(product, PackageRequest("pak", output, {}))
        assert [path.name for path in output.iterdir()] == ["app.pak"]
        assert (output / "app.pak").read_text(encoding="utf-8") == "last"

    def test_a_format_that_a_plugin_does_not_work_in_stops_with_both_names(self, tmp_path):
        steps = self.steps(tmp_path, ["pak", "installer"])
        steps.check_format("installer")
        with pytest.raises(InvalidOptionError, match=re.escape('The plugin "store" works in the package formats "installer" and "pak", not in "steam".')):
            steps.check_format("steam")
