class ScriptScope:
    """Reads the code of a JavaScript source without its comments and the contents of its literals."""

    # A slash starts a regular expression literal after these characters, and a division anywhere else.
    REGEX_STARTS = frozenset("(,=:[!&|?{};+-*%<>~^")

    @staticmethod
    def stripped(text: str) -> str:
        """The code of a script without its comments and the contents of its strings, template literals and regular expressions, so only the code that declares remains."""
        code = []
        index = 0
        significant = ""
        while index < len(text):
            character = text[index]
            following = text[index + 1] if index + 1 < len(text) else ""
            if character == "/" and following == "/":
                index = text.find("\n", index)
                index = len(text) if index < 0 else index
                continue
            if character == "/" and following == "*":
                index = text.find("*/", index + 2) + 2
                continue
            if character in "\"'`" or (character == "/" and (significant == "" or significant in ScriptScope.REGEX_STARTS)):
                index = ScriptScope.skip_literal(text, index, character)
                code.append(character * 2)
                significant = character
                continue
            code.append(character)
            if not character.isspace():
                significant = character
            index += 1
        return "".join(code)

    @staticmethod
    def skip_literal(text: str, index: int, quote: str) -> int:
        """Returns the index after the literal that starts at `index`, whose escapes it skips, with the classes of a regular expression, where a slash ends nothing."""
        position = index + 1
        in_class = False
        while position < len(text):
            character = text[position]
            if character == "\\":
                position += 2
                continue
            if quote == "/" and character == "[":
                in_class = True
            elif quote == "/" and character == "]":
                in_class = False
            elif character == quote and not in_class:
                return position + 1
            position += 1
        return position
