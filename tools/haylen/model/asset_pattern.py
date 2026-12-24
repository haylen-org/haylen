import re
from typing import ClassVar


class AssetPattern:
    """A pattern of asset paths in a rule of `haylen.json`, where `**` stands for any run of characters across folders, `*` for any run inside one folder and `?` for one character other than `/`, as the engine matches the rules of `content.delivery`."""

    WILDCARDS: ClassVar[dict[str, str]] = {"**/": "(?:.*/)?", "**": ".*", "*": "[^/]*", "?": "[^/]"}
    WILDCARD = re.compile(r"(\*\*/|\*\*|\*|\?)")

    @staticmethod
    def matches(pattern: str, path: str) -> bool:
        """Whether a path matches a pattern. The suffix of a file matches in any case and the rest of its path as it is."""
        parts = AssetPattern.WILDCARD.split(AssetPattern._with_lowercase_suffix(pattern))
        expression = "".join(AssetPattern.WILDCARDS.get(part, re.escape(part)) for part in parts)
        return re.fullmatch(expression, AssetPattern._with_lowercase_suffix(path), re.DOTALL) is not None

    @staticmethod
    def _with_lowercase_suffix(path: str) -> str:
        folder, slash, name = path.rpartition("/")
        stem, dot, suffix = name.rpartition(".")
        return f"{folder}{slash}{stem}{dot}{suffix.lower()}" if dot else path
