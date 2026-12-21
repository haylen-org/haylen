import subprocess

import pytest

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

        assert [path.name for path in sources] == ["EchoKitEngine.cpp", "EchoKitEngine.hpp", "EchoKit.cpp", "EchoKitPlugin.cpp", "EchoKitPlugin.hpp"]
        assert checked.returncode == 0, checked.stderr
        assert SourceFormat.unguarded_lambdas(sources) == []
