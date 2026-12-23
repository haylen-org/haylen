import re
from functools import cache


class NamespaceScope:
    """Reads the code of a C, C++ or Objective-C++ source without its comments, the contents of its literals and its preprocessor lines, and finds the blocks of that code."""

    TOKEN = re.compile(
        r"""(?P<raw>(?:u8|[uUL])?R"(?P<delimiter>[^(\s"]*)\([\s\S]*?\)(?P=delimiter)")|(?P<line>//[^\n]*)|(?P<block>/\*[\s\S]*?(?:\*/|\Z))|(?P<string>"(?:\\[\s\S]|[^"\\])*")|(?P<number>\b\d[\w']*)|(?P<character>'(?:\\.|[^'\\])*')"""
    )
    BRACE = re.compile(r"[{}]")
    DIRECTIVE = re.compile(r"^\s*#\s*(\w*)")
    OBJECTIVE_C_SECTION = re.compile(r"@(?:interface|implementation|protocol)\s+\w[^;{\n]*|@end\b")

    @staticmethod
    @cache
    def stripped(text: str) -> str:
        """The code of a source without its comments, the contents of its literals and its preprocessor lines, with each Objective-C section opened and closed as a statement, so only the code that declares remains."""
        code = NamespaceScope.TOKEN.sub(NamespaceScope.token_code, text)
        lines = iter(code.replace("\\\n", " ").splitlines())
        without_preprocessor, _ = NamespaceScope.branch(lines)
        return NamespaceScope.OBJECTIVE_C_SECTION.sub(";", without_preprocessor)

    @staticmethod
    def token_code(token: re.Match) -> str:
        """What a comment or a literal leaves in the code: nothing for a line comment, a space for a block comment, an empty literal for a string or a character, and the string of a language linkage, so the scan still tells `extern "C"` apart. A number keeps its digit separators, such as the one of `1'000`."""
        kind = token.lastgroup
        if kind == "number":
            return token.group(0)
        if kind == "line":
            return ""
        if kind == "block":
            return " "
        if kind == "character":
            return "' '"
        return '"C"' if token.group(0) == '"C"' else '""'

    @staticmethod
    def branch(lines) -> tuple[str, str | None]:
        """The code of one branch of a conditional of the preprocessor, or of the whole source, without its directives, and the directive that ends it."""
        kept = []
        for line in lines:
            directive = NamespaceScope.DIRECTIVE.match(line)
            if not directive:
                kept.append(line)
                continue
            word = directive.group(1)
            if word in ("if", "ifdef", "ifndef"):
                kept.append(NamespaceScope.conditional(lines))
            elif word in ("else", "elif", "elifdef", "elifndef", "endif"):
                return "\n".join(kept), word
        return "\n".join(kept), None

    @staticmethod
    def conditional(lines) -> str:
        """The code of every branch of a conditional, or of its first branch alone when a branch opens a block that a later branch closes, such as two heads of one function for two systems."""
        branches = []
        while True:
            code, end = NamespaceScope.branch(lines)
            branches.append(code)
            if end in ("endif", None):
                break
        balanced = all(code.count("{") == code.count("}") for code in branches)
        return "\n".join(branches) if balanced else branches[0]

    @staticmethod
    def matching_brace(code: str, index: int) -> int:
        depth = 0
        for brace in NamespaceScope.BRACE.finditer(code, index):
            depth += 1 if brace.group() == "{" else -1
            if depth == 0:
                return brace.start()
        raise ValueError("A brace of the source has no closing brace.")
