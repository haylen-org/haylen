import json
import re
from pathlib import Path
from typing import ClassVar

from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from tests.support.tracked_files import TrackedFiles


class ThemesTest:
    """Every theme file of the repository follows `theme.schema.json`: the files that the `ui.loadTheme` calls of its Lua sources name, and the JSON files of the content of a package that hold a theme, so a theme that an editor checks against the schema is the theme that the engine reads."""

    # A call names its file relative to the content folder of the package that the Lua source belongs to.
    LOAD = re.compile(r"""\bloadTheme\(\s*(['"])(?P<path>[^'"]+)\1""")
    # The sections that only a theme file holds, which a file of another kind, such as the translations of a language, never maps to an object.
    SECTIONS: ClassVar[frozenset[str]] = frozenset({"palette", "colors", "metrics", "fontFiles", "surfaces", "sounds", "tokens", "components", "forcedColors"})

    @staticmethod
    def package(path: Path) -> Path | None:
        """Returns the folder of the package that holds a file, the nearest folder with a `haylen.json`."""
        for folder in path.parents:
            if (folder / "haylen.json").is_file():
                return folder
        return None

    @staticmethod
    def loaded() -> tuple[set[Path], list[str]]:
        """Returns the files that the `ui.loadTheme` calls of the Lua sources name, and a sentence for every call whose file does not exist."""
        themes: set[Path] = set()
        missing: list[str] = []
        for name in TrackedFiles.names("*.lua"):
            source = Repository.ROOT / name
            package = ThemesTest.package(source)
            for match in ThemesTest.LOAD.finditer(source.read_text(encoding="utf-8")):
                theme = package / "content" / match["path"] if package else None
                if theme is None or not theme.is_file():
                    missing.append(f"The source `{name}` loads the theme `{match['path']}`, which is not a file of the content folder of its package.")
                    continue
                themes.add(theme)
        return themes, missing

    @staticmethod
    def holds_theme(document: object) -> bool:
        if not isinstance(document, dict) or not isinstance(document.get("name"), str):
            return False
        return any(isinstance(document.get(section), dict) for section in ThemesTest.SECTIONS)

    @staticmethod
    def found() -> tuple[list[Path], list[str]]:
        themes, missing = ThemesTest.loaded()
        for name in TrackedFiles.names("*.json"):
            path = Repository.ROOT / name
            if "content" in Path(name).parts and ThemesTest.holds_theme(json.loads(path.read_text(encoding="utf-8"))):
                themes.add(path)
        return sorted(themes), missing

    @staticmethod
    def problems(name: str, document: object) -> list[str]:
        """Describes every problem of a theme in a sentence that names its file and its key."""
        found = SchemaValidator.of("theme.schema.json").problems(document)
        return [f"In the theme `{name}`, {problem[0].lower()}{problem[1:]}" for problem in found]

    def test_every_theme_of_the_repository_follows_the_schema(self):
        themes, missing = ThemesTest.found()
        assert missing == []
        assert themes, "The repository holds no theme file, so the schema of themes checks nothing."

        problems = []
        for theme in themes:
            name = theme.relative_to(Repository.ROOT).as_posix()
            problems += ThemesTest.problems(name, json.loads(theme.read_text(encoding="utf-8")))
        assert problems == []

    def test_the_schema_takes_the_palette_the_tokens_the_styles_and_the_forced_colors(self):
        theme = {
            "name": "harbor",
            "highContrast": False,
            "palette": {"blue": {"500": "#FF3A66E0", "700": "#2C52C0"}, "white": "#FFF"},
            "colors": {"accent": "palette.blue.500", "surfaceTint": "palette.blue.700"},
            "tokens": {
                "space": {"none": 0, "small": 8, "medium": 16},
                "radius": {"medium": 12, "full": 999},
                "elevation": {"2": {"key": {"y": 1, "blur": 2, "opacity": 0.3}, "ambient": {"y": 2, "blur": 6, "spread": 2, "opacity": 0.15, "color": "shadow"}, "tint": 0.08}},
                "motion": {"durations": {"short": 0.1}, "easings": {"standard": [0.2, 0, 0, 1]}, "springs": {"snappy": {"stiffness": 400, "damping": 30, "mass": 1}}},
                "type": {"titleLarge": {"font": "default", "size": 44, "weight": 600, "italic": False}},
                "density": "compact",
            },
            "components": {
                "button": {
                    "radius": "radius.full",
                    "padding": ["space.small", "space.medium"],
                    "elevation": "elevation.1",
                    "font": "type.labelLarge",
                    "hovered": {"background": "hover"},
                    "label": {"color": "onAccent", "pressed": {"opacity": 0.8}},
                    "variants": {"primary": {"background": {"gradient": "linear", "angle": 90, "stops": ["accent", {"color": "oklch(0.7 0.15 250)", "at": 0.8}]}}},
                },
            },
            "classes": {"quiet": {"background": {"surface": "card"}, "border": {"width": 1, "color": "border", "style": "dashed"}, "colors": {"accent": "#2E9E62"}}},
            "forcedColors": {"accent": "highlight", "hover": {"color": "highlight", "alpha": 0.2}},
        }
        assert ThemesTest.problems("harbor.json", theme) == []

    def test_a_problem_names_the_file_and_the_key(self):
        theme = {"name": "harbor", "colors": {"acent": "#FF3A66E0", "text": "blue"}, "components": {"button": {"hovered": {"label": {}}, "variants": {"primary": {"elevation": 7}}}}}
        problems = ThemesTest.problems("harbor.json", theme)
        assert any(problem.startswith('In the theme `harbor.json`, the key "colors" has the unknown value "acent".') for problem in problems)
        assert any(problem.startswith('In the theme `harbor.json`, the key "colors.text" does not have a form that it takes.') for problem in problems)
        assert any(problem.startswith('In the theme `harbor.json`, the key "components.button.hovered" has the unknown keys "label".') for problem in problems)
        assert any(problem.startswith('In the theme `harbor.json`, the key "components.button.variants.primary.elevation" does not have a form that it takes.') for problem in problems)
