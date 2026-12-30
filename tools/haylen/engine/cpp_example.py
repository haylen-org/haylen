import re
from dataclasses import dataclass
from pathlib import PurePosixPath
from typing import ClassVar


@dataclass(frozen=True)
class CppExample:
    """A whole example of C++ of a page of the docs, one that brings its includes, with the page and the line that its code starts at. An example is a file as it stands, or statements that a reader puts into a function of a plugin or an app, which use the engine and an owner that the function has. A comment in its first line may name the file that the example is, such as `// plugins/wind/engine/WindEngine.hpp`, which the other examples of the page then include by its name. A comment of Markdown right above the example, which starts with the line `<!-- example`, holds the C++ that the example builds on, such as the declaration of a type of an earlier example and the function with what the statements take, such as `void example(haylen::nodes::World& world)`, or a file that the example includes, whose first line names it as above."""

    BLOCK: ClassVar = re.compile(r"(?:^<!-- example\n((?:(?!-->).)*)-->\n\n?)?^```cpp\n(.*?)^```", re.DOTALL | re.MULTILINE)
    NAMED: ClassVar = re.compile(r"// (\S+\.[hc]pp)\n")
    # What hides the braces and the semicolons inside of it: a comment, a raw string, a string or a character.
    QUOTED: ClassVar = re.compile(r'//[^\n]*|/\*.*?\*/|R"([^(\s]*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|(?<!\w)\'(?:\\.|[^\'\\\n])*\'', re.DOTALL)
    DEFINITION: ClassVar = re.compile(r"(?:namespace|class|struct|enum|union|template|using|typedef|extern|static_assert|inline|HAYLEN_PLUGIN_EXPORT)\b")
    STATEMENT: ClassVar = re.compile(r"(?:if|for|while|switch|do|try|return)\b|\{")
    GOES_ON: ClassVar = re.compile(r"\s*(?:[;,.)(\]{]|->|else\b|while\b|catch\b)")
    FUNCTION: ClassVar = "void example(haylen::core::Engine& engine, HaylenOwner owner)"
    TAKES: ClassVar = re.compile(r"^void (?:\w+::)?example\(.*\)$", re.MULTILINE)

    page: str
    line: int
    text: str
    setup_line: int = 0
    setup: str = ""

    @staticmethod
    def read(page: str, content: str) -> list[CppExample]:
        """The whole examples of a page in their order."""
        examples = []
        for match in CppExample.BLOCK.finditer(content):
            setup, text = match.group(1) or "", match.group(2)
            line, setup_line = (content.count("\n", 0, max(match.start(group), 0)) + 1 for group in (2, 1))
            if re.search(r"^#include ", text, re.MULTILINE):
                examples.append(CppExample(page, line, text, setup_line, setup))
        return examples

    @property
    def name(self) -> str:
        """The name of the file that the check writes the example to."""
        return f"example-{self.line}.cpp"

    def files(self) -> dict[str, str]:
        """The files that the examples of the page include, by their paths: the one that the example says it is and the one that its comment holds."""
        files = {}
        if named := CppExample.NAMED.match(self.text):
            files[PurePosixPath(named.group(1)).name] = self.source()
        if included := CppExample.NAMED.match(self.setup):
            files[included.group(1)] = self.setup
        return files

    def source(self) -> str:
        """The file that the compiler checks, whose lines name the page and the line of the docs that they come from. The statements of an example stand in a function after its includes and definitions."""
        chunks = self.chunks()
        setup = "" if CppExample.NAMED.match(self.setup) else self.setup
        # What stands before the last definition belongs to the file, such as a variable that a function after it reads.
        defined = max((index for index, (_, chunk) in enumerate(chunks) if chunk.endswith(("}", "};")) and not CppExample.is_statement(chunk)), default=-1)
        statements = [self.placed(line, chunk) for line, chunk in chunks[defined + 1 :] if CppExample.is_statement(chunk)]
        if not statements and not setup:
            return "\n".join([*(self.placed(line, chunk) for line, chunk in chunks), ""])

        directives = [self.placed(line, chunk) for line, chunk in chunks if chunk.startswith("#")]
        definitions = [self.placed(line, chunk) for index, (line, chunk) in enumerate(chunks) if not chunk.startswith("#") and (index <= defined or not CppExample.is_statement(chunk))]
        includes = ['#line 1 "the function of the check"', '#include "haylen/contract/HaylenContract.h"', '#include "haylen/core/Engine.hpp"']
        takes = CppExample.TAKES.search(setup)
        # An empty line stands in for the function, so every line of the setup keeps its number.
        before = [self.placed(self.setup_line, CppExample.TAKES.sub("", setup))] if setup else []
        function = [f"{takes.group() if takes else CppExample.FUNCTION} {{", *statements, "}"] if statements else []
        return "\n".join([*directives, *includes, *before, *definitions, *function, ""])

    def placed(self, line: int, chunk: str) -> str:
        return f'#line {line} "{self.page}"\n{chunk}'

    @staticmethod
    def is_statement(chunk: str) -> bool:
        """Whether a chunk at the top of an example belongs into a function: anything but a line of the preprocessor, a declaration of a type or a name and the definition of a function."""
        code = CppExample.QUOTED.sub(lambda match: " " if match.group().startswith("/") else '""', chunk).strip()
        if not code or code.startswith("#") or CppExample.DEFINITION.match(code):
            return False
        if CppExample.STATEMENT.match(code) or not code.endswith("}"):
            return True
        head = code[: code.index("{")]
        return "(" not in head or "=" in head

    def chunks(self) -> list[tuple[int, str]]:
        """The lines of the preprocessor, the declarations, the definitions and the statements at the top of the example, each with its line in the page."""
        chunks: list[tuple[int, str]] = []
        start = position = depth = 0
        while position < len(self.text):
            quoted = CppExample.QUOTED.match(self.text, position)
            if quoted and not self.text[start:position].lstrip().startswith("#"):
                position = quoted.end()
                continue

            character = self.text[position]
            position += 1
            depth += (character in "({[") - (character in ")}]")
            directive = character == "\n" and self.text[start:position].lstrip().startswith("#")
            closed = character == "}" and not CppExample.GOES_ON.match(self.text, position)
            if depth == 0 and (character == ";" or directive or closed):
                chunks.append(self.chunk(start, position))
                start = position
        if self.text[start:].strip():
            chunks.append(self.chunk(start, len(self.text)))
        return chunks

    def chunk(self, start: int, end: int) -> tuple[int, str]:
        """The text of a chunk without the empty lines before it, and the line of the page that it starts at."""
        text = self.text[start:end]
        skipped = len(text) - len(text.lstrip())
        return self.line + self.text.count("\n", 0, start + skipped), text.strip()
