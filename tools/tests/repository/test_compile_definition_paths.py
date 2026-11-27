import re

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class CompileDefinitionPathsTest:
    """No compile definition carries a path of the tree that builds it, in the CMake files of the repository and in the CMake text that the tooling writes from its Python, since sccache with `SCCACHE_BASEDIRS` hashes a compile without the folder of its tree, so an object that held such a path would reach another tree with the path of the first one. A program finds such paths at run time instead, as the test programs read the paths file next to them."""

    # The commands that hand definitions to the compiler, read from their name to the parenthesis that closes their call, and the properties of definitions, read to the end of their line.
    COMMAND = re.compile(r"\b(?:target_compile_definitions|add_compile_definitions|add_definitions)\s*\(")
    PROPERTY = re.compile(r"\b(?:INTERFACE_)?COMPILE_DEFINITIONS\b[^\n]*")
    # A variable that names a file, a folder or a program: the folders of CMake and of a project, and every variable whose name ends as the name of a path or of a program that `find_program` found does, such as `HAYLEN_UV` and `HAYLEN_SHADERC`, read as `${name}` or as `@name@` of a configured file, and the generator expressions that name the files and folders of targets.
    PATH_VARIABLE = re.compile(r"(?:\$\{|@)(\w*(?:DIR|DIRECTORY|ROOT|PATH|PREFIX|FOLDER|FILE|EXECUTABLE|PROGRAM|COMPILER|COMMAND|SHADERC|_UV)|CMAKE_\w+_DIR)(?:\}|@)", re.IGNORECASE)
    TARGET_PATH = re.compile(r"\$<TARGET_(?:FILE|LINKER_FILE|SONAME_FILE|PDB_FILE|BUNDLE_DIR|BUNDLE_CONTENT_DIR|FILE_DIR|LINKER_FILE_DIR|SONAME_FILE_DIR|PDB_FILE_DIR)\b")

    @staticmethod
    def calls(text: str) -> list[tuple[int, str]]:
        """The text of every call or property that hands definitions to the compiler, with the line it starts on, without the lines of comments of CMake."""
        code = "\n".join("" if line.lstrip().startswith("#") else line for line in text.splitlines())
        found = []
        for match in CompileDefinitionPathsTest.COMMAND.finditer(code):
            depth = 0
            end = match.end() - 1
            for end in range(match.end() - 1, len(code)):
                depth += {"(": 1, ")": -1}.get(code[end], 0)
                if depth == 0:
                    break
            found.append((code.count("\n", 0, match.start()) + 1, code[match.start() : end + 1]))
        for match in CompileDefinitionPathsTest.PROPERTY.finditer(code):
            found.append((code.count("\n", 0, match.start()) + 1, match.group(0)))
        return sorted(found)

    @staticmethod
    def paths(call: str) -> list[str]:
        """The path variables and generator expressions that a call hands the compiler."""
        variables = [match.group(0) for match in CompileDefinitionPathsTest.PATH_VARIABLE.finditer(call)]
        targets = [match.group(0) for match in CompileDefinitionPathsTest.TARGET_PATH.finditer(call)]
        return variables + targets

    def test_no_compile_definition_carries_a_path(self):
        names = TrackedFiles.names("*CMakeLists.txt", "*.cmake", "*.cmake.in", "tools/haylen/*.py")
        found = []
        for name in names:
            for number, call in CompileDefinitionPathsTest.calls((Repository.ROOT / name).read_text(encoding="utf-8")):
                for path in CompileDefinitionPathsTest.paths(call):
                    found.append(f"{name}:{number}: {path}")
        assert found == []

    def test_finds_the_paths_of_a_definition(self):
        text = 'target_compile_definitions(app PRIVATE DATA="${CMAKE_CURRENT_LIST_DIR}/data"\n  LIBRARY="$<TARGET_FILE:native>" ROOT="${HAYLEN_ENGINE_DIR}/..")\nset(kept "${CMAKE_BINARY_DIR}")\n'
        calls = CompileDefinitionPathsTest.calls(text)
        assert [number for number, _ in calls] == [1]
        assert CompileDefinitionPathsTest.paths(calls[0][1]) == ["${CMAKE_CURRENT_LIST_DIR}", "${HAYLEN_ENGINE_DIR}", "$<TARGET_FILE"]
        assert CompileDefinitionPathsTest.paths('add_definitions(-DTOOL="${HAYLEN_SHADERC}" -DUV="${HAYLEN_UV}")') == ["${HAYLEN_SHADERC}", "${HAYLEN_UV}"]
        assert CompileDefinitionPathsTest.paths('add_compile_definitions(HAYLEN_TEST_PLAYERS "MODE=${HAYLEN_SANITIZERS}")') == []
