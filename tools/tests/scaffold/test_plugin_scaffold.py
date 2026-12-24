import subprocess

import pytest

from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.engine.source_format import SourceFormat
from haylen.scaffold.plugin_scaffold import PluginScaffold
from haylen.toolchains.build_tools import BuildTools


class PluginScaffoldTest:
    """The C, C++ and Objective-C code that "haylen plugin new" writes keeps the format of the plugin, so the template keeps the rules of the code it becomes, which the format check of the repository cannot read while the names of its files hold tokens."""

    IDENTIFIER = "echo-kit"

    def test_the_code_of_a_new_plugin_is_formatted(self, tmp_path):
        formatter = BuildTools.CLANG_FORMAT.find()
        if formatter is None:
            pytest.skip('This machine lacks "clang-format", which checks the format of the code of a new plugin.')
        folder = tmp_path / PluginScaffoldTest.IDENTIFIER
        PluginScaffold.create(folder, PluginScaffoldTest.IDENTIFIER)
        sources = sorted(path for path in folder.rglob("*") if path.suffix in SourceFormat.EXTENSIONS)

        checked = subprocess.run([formatter, "--style=file", "--dry-run", "--Werror", *sources], capture_output=True, text=True, encoding="utf-8", check=False)

        assert [path.name for path in sources] == [
            "EchoKitContract.cpp",
            "EchoKitContract.hpp",
            "EchoKitEngine.cpp",
            "EchoKitEngine.hpp",
            "EchoKitProcess.cpp",
            "EchoKitProcess.hpp",
            "EchoKitEngineTests.cpp",
            "EchoKitProcessTests.cpp",
        ]
        assert checked.returncode == 0, checked.stderr
        assert SourceFormat.unguarded_lambdas(sources) == []

    def test_a_new_plugin_brings_a_tool_extension_named_after_its_id_with_its_locked_project(self, tmp_path):
        folder = tmp_path / PluginScaffoldTest.IDENTIFIER
        manifest = PluginScaffold.create(folder, PluginScaffoldTest.IDENTIFIER)

        [extension] = [contribution.fields for contribution in manifest.contributions if contribution.type == "toolExtension"]

        assert (extension["name"], extension["commands"], extension["python"]) == ("echoKit", ("echoKitEcho",), {"module": "extensions.echo"})
        assert [name for name in ("pyproject.toml", "uv.lock", "extensions/echo.py") if not (folder / "tooling" / name).is_file()] == []

    def test_an_id_that_java_reserves_needs_a_package_of_its_own(self, tmp_path):
        folder = tmp_path / "switch"

        with pytest.raises(InvalidOptionError, match='because Java reserves the word "switch"'):
            PluginScaffold.create(folder, "switch")

        assert not folder.exists()
        PluginScaffold.create(folder, "switch", "com.example.lights")
        assert next((folder / "android").rglob("*.kt")).read_text(encoding="utf-8").startswith("package com.example.lights\n")
