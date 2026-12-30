import json
import re
from pathlib import Path

import pytest

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.engine.cpp_example import CppExample
from haylen.engine.cpp_example_check import CppExampleCheck
from haylen.toolchains.build_tools import BuildTools
from tests.support.recorded_commands import RecordedCommands


class CppExamplesTest:
    """The check of the C++ examples of the docs: it takes the ones that bring their includes, puts loose statements into a function, names the page and the line of every piece for the errors of the compiler and compiles without building the engine."""

    PAGE = """# Fog

```cpp
fog.fade(2.0F);
```

```cpp
#include "haylen/fog/Fog.hpp"

using haylen::fog::Fog;

// Thickens the fog; the braces of a text, such as "}", end nothing.
void thicken(Fog& fog) {
    if (fog.isThin()) {
        fog.add({.name = "};", .share = 0.5F});
    }
}

const Fog fog = Fog::create({.density = 0.2F});
for (int step = 0; step < 3; ++step) {
    thicken(fog);
}
```

```cpp
// plugins/fog/engine/FogEngine.hpp
#include "haylen/fog/Fog.hpp"

class FogEngine final {
};
```

<!-- example
struct Lamp;
void example(Lamp& lamp)
-->
```cpp
#include "haylen/fog/Fog.hpp"

lamp.shine();
```
"""

    def test_an_example_becomes_a_file_whose_lines_name_the_page(self):
        loose, whole, _ = CppExample.read("docs/fog.md", CppExamplesTest.PAGE)

        assert loose.source().splitlines() == [
            '#line 8 "docs/fog.md"',
            '#include "haylen/fog/Fog.hpp"',
            '#line 1 "the function of the check"',
            '#include "haylen/contract/HaylenContract.h"',
            '#include "haylen/core/Engine.hpp"',
            '#line 10 "docs/fog.md"',
            "using haylen::fog::Fog;",
            '#line 12 "docs/fog.md"',
            '// Thickens the fog; the braces of a text, such as "}", end nothing.',
            "void thicken(Fog& fog) {",
            "    if (fog.isThin()) {",
            '        fog.add({.name = "};", .share = 0.5F});',
            "    }",
            "}",
            "void example(haylen::core::Engine& engine, HaylenOwner owner) {",
            '#line 19 "docs/fog.md"',
            "const Fog fog = Fog::create({.density = 0.2F});",
            '#line 20 "docs/fog.md"',
            "for (int step = 0; step < 3; ++step) {",
            "    thicken(fog);",
            "}",
            "}",
        ]
        assert "void example(" not in whole.source(), "A file that only defines things stays as it is."
        assert (loose.files(), list(whole.files())) == ({}, ["FogEngine.hpp"])

    def test_what_stands_before_the_last_definition_stays_in_the_file(self):
        example = CppExample.read("docs/fog.md", "```cpp\n#include <atomic>\n\nstd::atomic<int> steps = 0;\n\nvoid step() {\n    ++steps;\n}\n\nstep();\n```\n")[0]

        assert example.source().splitlines()[5:] == [
            '#line 4 "docs/fog.md"',
            "std::atomic<int> steps = 0;",
            '#line 6 "docs/fog.md"',
            "void step() {",
            "    ++steps;",
            "}",
            f"{CppExample.FUNCTION} {{",
            '#line 10 "docs/fog.md"',
            "step();",
            "}",
        ]

    def test_a_comment_above_an_example_may_be_the_file_that_it_includes(self):
        example = CppExample.read(
            "docs/lamp.md", '<!-- example\n// ../engine/Lamp.hpp\nclass Lamp {};\n-->\n```cpp\n#include "../engine/Lamp.hpp"\n\nLamp make();\n\nclass Post : public Lamp {};\n```\n'
        )[0]

        assert example.files() == {"../engine/Lamp.hpp": "// ../engine/Lamp.hpp\nclass Lamp {};\n"}
        assert example.source().count("class Lamp") == 0

    def test_a_comment_above_an_example_holds_what_it_builds_on(self):
        example = CppExample.read("docs/fog.md", CppExamplesTest.PAGE)[2]

        assert example.source().splitlines()[5:] == ['#line 34 "docs/fog.md"', "struct Lamp;", "", "", "void example(Lamp& lamp) {", '#line 40 "docs/fog.md"', "lamp.shine();", "}"]

    @pytest.fixture
    def tree(self, tmp_path, monkeypatch) -> Path:
        monkeypatch.setattr(Repository, "ROOT", tmp_path)
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "build")
        monkeypatch.setattr(EngineTree, "command", lambda self, configuration, *options: ["cmake", *options])
        monkeypatch.setattr(EngineTree, "ensure", lambda self, command, env=None: None)
        monkeypatch.setattr(type(BuildTools.NINJA), "require", lambda self: Path(f"/usr/bin/{self.name}"))
        (tmp_path / "docs").mkdir()
        (tmp_path / "docs" / "fog.md").write_text(CppExamplesTest.PAGE, encoding="utf-8")

        tree = tmp_path / "build" / EngineTree.host_name("Debug")
        tree.mkdir(parents=True)
        compile_command = f"/usr/bin/sccache /usr/bin/clang++ -DFOG=1 -I{tmp_path}/engine/src -I/deps/lua -Wall -g -std=c++20 -o a.o -c {tmp_path}/engine/lua/tests/A.cpp"
        entries = [{"directory": str(tree), "file": str(tmp_path / file), "command": compile_command} for file in ("engine/src/Fog.cpp", "engine/lua/tests/A.c", "engine/lua/tests/A.cpp")]
        (tree / "compile_commands.json").write_text(json.dumps(entries), encoding="utf-8")
        (tree / "build.ninja").write_text("build cmake_object_order_depends_target_haylen-engine: phony a.h\n", encoding="utf-8")
        return tree

    def test_the_check_only_reads_the_examples_with_the_command_of_a_test(self, tmp_path, tree):
        recorded = RecordedCommands(tmp_path)

        assert CppExampleCheck(recorded.context).run([]) == {"tree": str(tree), "examples": 3}

        assert recorded.commands[-1][-1] == "haylen-examples"
        lines = (tree / "examples.ninja").read_text(encoding="utf-8").splitlines()
        command = next(line for line in lines if line.startswith("  command = "))
        assert command.startswith("  command = /usr/bin/clang++ -DFOG=1 -I/deps/lua -std=c++20 -I")
        assert command.endswith("-fsyntax-only -I$page $source")
        page = tree / "examples" / "docs" / "fog"
        assert sorted(file.name for file in page.iterdir()) == ["FogEngine.hpp", "example-26.cpp", "example-38.cpp", "example-8.cpp"]

    def test_a_folder_without_examples_is_refused(self, tmp_path, tree):
        with pytest.raises(InvalidOptionError, match=re.escape("No page in the given paths holds a C++ example with its includes.")):
            CppExampleCheck(RecordedCommands(tmp_path).context).run([str(tmp_path / "engine")])
