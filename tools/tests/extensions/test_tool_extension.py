import re

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.extensions.tool_extension import ToolExtension
from haylen.model.core_contributions import CoreContributions
from tests.support.tooling_fixture import ToolingFixture


class ToolExtensionTest:
    """The tool extensions of the plugins of a project: the command of a Python extension with the lock of its plugin, an extension without an executable for this machine, and the secret parameters that never reach a project."""

    def resolve(self, tmp_path, contribution: dict, parameters: dict | None = None, values: dict | None = None):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"tiles": {"parameters": values or {}}}})
        document = {"contributions": [{"type": "toolExtension", "platforms": ["fake"], "name": "tiles", "kinds": ["importer"], "files": [".tmx"], **contribution}]}
        plugin = fixture.plugin(app, "tiles", document | {"parameters": parameters or {}})
        return plugin, fixture.resolve(app)

    def test_a_python_extension_runs_with_the_lock_of_its_plugin(self, tmp_path):
        plugin, product = self.resolve(tmp_path, {"python": {"module": "tiles_tools.importer"}})
        extension = ToolExtension.of(product.primary.plugins, product.primary.contributions, "importer")[0]
        assert extension.takes("content/maps/island.tmx") and not extension.takes("content/maps/island.png")
        with pytest.raises(MissingToolchainError, match=re.escape('lacks "pyproject.toml" and "uv.lock".')):
            extension.command()
        (plugin / "tooling").mkdir()
        (plugin / "tooling" / "pyproject.toml").write_text('[project]\nname = "tiles-tools"\nversion = "1.0.0"\n', encoding="utf-8")
        (plugin / "tooling" / "uv.lock").write_text("version = 1\n", encoding="utf-8")
        assert extension.command() == ["uv", "run", "--locked", "--quiet", "--project", plugin / "tooling", "python", "-m", "tiles_tools.importer"]
        assert ToolExtension.of(product.primary.plugins, product.primary.contributions, "command") == ()

    def test_an_extension_without_an_executable_for_this_machine_names_the_machines_it_runs_on(self, tmp_path):
        others = sorted(name for name, machine in CoreContributions.HOSTS.items() if machine != (Host.system(), Host.architecture()))
        _, product = self.resolve(tmp_path, {"executables": dict.fromkeys(others, "tooling/tiles")})
        named = ", ".join(f'"{name}"' for name in others)
        with pytest.raises(MissingToolchainError, match=re.escape(f"only for {named}.")):
            ToolExtension.of(product.primary.plugins, product.primary.contributions)[0].command()

    def test_a_secret_parameter_never_takes_a_value_of_the_app_or_reaches_a_contribution(self, tmp_path):
        secret = {"token": {"type": "string", "description": "The token.", "secret": True, "environment": "TILES_TOKEN"}}
        with pytest.raises(UnsupportedTargetError, match=re.escape('gives the secret parameter "token", whose value comes from the environment variable "TILES_TOKEN" alone.')):
            self.resolve(tmp_path / "given", {"python": {"module": "tiles"}}, secret, {"token": "abc"})
        with pytest.raises(InvalidManifestError, match=re.escape('names the secret parameter "token" in "${token}"')):
            self.resolve(tmp_path / "placed", {"python": {"module": "${token}"}}, secret)
