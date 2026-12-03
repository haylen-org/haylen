import re

from haylen.core.repository import Repository


class ShaderLoopsTest:
    """The loops of the shaders of the engine end only through their condition or a `break`, and skip work inside an `if`, never through `continue` or a `return` inside the loop. Some compilers of OpenGL ES compile those wrong: the OpenGL ES 3.0 of SwiftShader 4.0.0.1, which the Android emulator draws through on a Linux host, ends a loop for a pixel that takes `continue` and returns wrong values from a `return` inside a loop."""

    COMMENTS = re.compile(r"//[^\n]*|/\*.*?\*/", re.DOTALL)
    LOOP = re.compile(r"\b(?:for|while)\s*\(|\bdo\b")
    JUMP = re.compile(r"\b(continue|return)\b")

    @staticmethod
    def blank(comment: re.Match[str]) -> str:
        """A comment as the line breaks it holds, so the lines of the source keep their numbers."""
        return "\n" * comment.group().count("\n")

    @staticmethod
    def closing(text: str, start: int, opening: str, closing: str) -> int:
        """The index just past the bracket that closes the one at `start`."""
        depth = 0
        for index in range(start, len(text)):
            if text[index] == opening:
                depth += 1
            elif text[index] == closing:
                depth -= 1
                if depth == 0:
                    return index + 1
        return len(text)

    @staticmethod
    def loop_jumps(source: str) -> list[tuple[int, str]]:
        """The lines and the statements of every `continue` and every `return` inside a loop of a shader source."""
        text = ShaderLoopsTest.COMMENTS.sub(ShaderLoopsTest.blank, source)
        found = set()
        for loop in ShaderLoopsTest.LOOP.finditer(text):
            body = loop.end()
            if loop.group().startswith(("for", "while")):
                body = ShaderLoopsTest.closing(text, loop.end() - 1, "(", ")")
            while body < len(text) and text[body].isspace():
                body += 1
            end = ShaderLoopsTest.closing(text, body, "{", "}") if text.startswith("{", body) else text.find(";", body) + 1
            for jump in ShaderLoopsTest.JUMP.finditer(text, body, end):
                found.add((text.count("\n", 0, jump.start()) + 1, jump.group()))
        return sorted(found)

    def test_no_loop_of_a_shader_of_the_engine_continues_or_returns(self):
        found = []
        for path in sorted(Repository.ENGINE.rglob("*.glsl")):
            relative = path.relative_to(Repository.ROOT).as_posix()
            for line, jump in ShaderLoopsTest.loop_jumps(path.read_text(encoding="utf-8")):
                found.append(
                    f"The shader {relative} takes {jump} inside a loop at line {line}, which some compilers of OpenGL ES compile wrong. End the loop through its condition or a break, and skip work inside an if."
                )
        assert found == []

    def test_the_scan_finds_every_jump_inside_a_loop(self):
        source = "float f() {\n    for (int i = 0; i < 4; ++i) {\n        if (i == 1) {\n            continue;\n        }\n        // return in a comment\n        if (i == 2) return 1.0;\n    }\n    while (true) return 2.0;\n    return 0.0;\n}\n"
        assert ShaderLoopsTest.loop_jumps(source) == [(4, "continue"), (7, "return"), (9, "return")]
