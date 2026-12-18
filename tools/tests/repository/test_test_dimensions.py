import re
from pathlib import Path
from typing import ClassVar

from haylen.core.repository import Repository


class TestDimensionsTest:
    """Every test of the test project declares the dimension that its code uses, the sections of its menu that name a dimension hold no category of the other one, so the filter and the marks of the menu tell the truth, and every test of 3D shows its scene on the 3D stage unless its manifest marks it as a world of its own."""

    SOURCE = Repository.ROOT / "samples" / "tests" / "source"
    CATALOG = SOURCE / "harness" / "catalog.lua"
    ENTRY = re.compile(r"\{code = '(?P<code>[A-Z0-9]+-\d{3})',(?P<fields>.*?)\bmodule = '(?P<module>[a-z0-9-]+)'")
    DIMENSION = re.compile(r"\bdimension = '([^']*)'")
    WORLD = re.compile(r"\bworld = true\b")
    STAGE = "harness.stage3d"
    REQUIRE = re.compile(r"""\brequire\(\s*['"]([^'"]+)['"]\s*\)""")
    SECTION = re.compile(r"\{id = '[a-z0-9-]+', title = '(?P<title>[^']+)', folders = \{(?P<folders>[^}]*)\}\}")
    MODULE_3D = re.compile(r"haylen\.[a-z0-9]+3d")
    DIMENSIONS: ClassVar[set[str]] = {"2d", "3d", "both"}
    # The modules of 3D that no module name ending in "3d" names: glTF, which is 3D by nature, and the 3D stage of the harness.
    MODULES_3D: ClassVar[set[str]] = {"haylen.gltf", "harness.stage3d"}

    @staticmethod
    def file_of(module: str) -> Path:
        return TestDimensionsTest.SOURCE / Path(*module.split(".")).with_suffix(".lua")

    @staticmethod
    def requires(module: str, seen: set[str]) -> set[str]:
        """The modules that a module of the project requires, with those that its own modules of the harness and the categories require in turn."""
        if module in seen:
            return set()
        seen.add(module)
        path = TestDimensionsTest.file_of(module)
        if not path.is_file():
            return set()
        found = set()
        for name in TestDimensionsTest.REQUIRE.findall(path.read_text(encoding="utf-8")):
            found.add(name)
            if name.startswith(("harness.", "categories.")):
                found |= TestDimensionsTest.requires(name, seen)
        return found

    @staticmethod
    def is_3d(module: str) -> bool:
        return TestDimensionsTest.MODULE_3D.fullmatch(module) is not None or module in TestDimensionsTest.MODULES_3D

    @staticmethod
    def problem(code: str, dimension: str | None, module: str) -> str | None:
        """What is wrong with the dimension of a test, or nothing when it matches the modules the test uses."""
        if dimension not in TestDimensionsTest.DIMENSIONS:
            return f'{code} needs a "dimension" of "2d", "3d" or "both".'
        uses_3d = any(TestDimensionsTest.is_3d(name) for name in TestDimensionsTest.requires(module, set()))
        if dimension == "2d" and uses_3d:
            return f'{code} is marked "2d" and uses a module of 3D.'
        if dimension != "2d" and not uses_3d:
            return f'{code} is marked "{dimension}" and uses no module of 3D.'
        own = TestDimensionsTest.REQUIRE.findall(TestDimensionsTest.file_of(module).read_text(encoding="utf-8"))
        if dimension == "both" and "haylen.graphics2d" not in own:
            return f'{code} is marked "both" and draws nothing with the 2D renderer.'
        return None

    @staticmethod
    def stage_problem(code: str, dimension: str | None, module: str, world: bool) -> str | None:
        """What is wrong with the scene of a test of 3D, which shows its subject on the 3D stage unless its manifest marks it as a world of its own, or nothing."""
        if dimension == "2d":
            return f'{code} is marked "world" and is a test of 2D.' if world else None
        on_stage = TestDimensionsTest.STAGE in TestDimensionsTest.requires(module, set())
        if world and on_stage:
            return f'{code} is marked "world" and shows its scene on the 3D stage.'
        if not world and not on_stage:
            return f'{code} is a test of 3D that neither shows its scene on the 3D stage nor is marked "world".'
        return None

    @staticmethod
    def entries(manifest: Path) -> list[tuple[str, str | None, str, bool]]:
        """The code, the dimension, the module and the mark of a world of its own of every test of a manifest."""
        folder = manifest.parent.name
        found = []
        for line in manifest.read_text(encoding="utf-8").splitlines():
            entry = TestDimensionsTest.ENTRY.search(line)
            if entry is None:
                continue
            dimension = TestDimensionsTest.DIMENSION.search(entry.group("fields"))
            world = TestDimensionsTest.WORLD.search(line[entry.end() :]) is not None
            found.append((entry.group("code"), dimension.group(1) if dimension else None, f"categories.{folder}.{entry.group('module')}", world))
        return found

    @staticmethod
    def manifests() -> list[Path]:
        return sorted((TestDimensionsTest.SOURCE / "categories").glob("*/manifest.lua"))

    @staticmethod
    def named_dimensions(title: str) -> set[str]:
        """The dimension that the title of a section names alone, or none for a title that names both or neither."""
        if "2D" in title and "3D" not in title:
            return {"2d"}
        if "3D" in title and "2D" not in title:
            return {"3d"}
        return set()

    @staticmethod
    def section_problems(catalog: str, dimensions: dict[str, set[str]]) -> list[str]:
        """The categories that sit in a section whose title names one dimension while every test of the category is of the other one."""
        problems = []
        for section in TestDimensionsTest.SECTION.finditer(catalog):
            title = section.group("title")
            names = TestDimensionsTest.named_dimensions(title)
            for folder in re.findall(r"'([a-z0-9-]+)'", section.group("folders")):
                held = dimensions.get(folder, set())
                if names and held and not (held & (names | {"both"})):
                    problems.append(f'The section "{title}" holds "{folder}", whose tests are all of another dimension.')
        return problems

    def test_every_test_declares_the_dimension_that_its_code_uses(self):
        manifests = TestDimensionsTest.manifests()
        assert manifests
        problems = []
        for manifest in manifests:
            for code, dimension, module, _ in TestDimensionsTest.entries(manifest):
                problem = TestDimensionsTest.problem(code, dimension, module)
                if problem:
                    problems.append(problem)
        assert problems == []

    def test_the_sections_of_a_dimension_hold_categories_of_that_dimension(self):
        dimensions = {manifest.parent.name: {dimension for _, dimension, _, _ in TestDimensionsTest.entries(manifest)} for manifest in TestDimensionsTest.manifests()}
        catalog = TestDimensionsTest.CATALOG.read_text(encoding="utf-8")
        assert TestDimensionsTest.SECTION.search(catalog)
        assert TestDimensionsTest.section_problems(catalog, dimensions) == []

    def test_every_test_of_3d_shows_the_stage_or_builds_its_world(self):
        manifests = TestDimensionsTest.manifests()
        assert manifests
        problems = []
        for manifest in manifests:
            for code, dimension, module, world in TestDimensionsTest.entries(manifest):
                problem = TestDimensionsTest.stage_problem(code, dimension, module, world)
                if problem:
                    problems.append(problem)
        assert problems == []

    def test_the_stage_check_names_a_test_off_the_stage_and_a_world_on_it(self):
        assert TestDimensionsTest.stage_problem("G3D-004", "3d", "categories.graphics-3d.shadows", False) is None
        assert TestDimensionsTest.stage_problem("G3D-027", "3d", "categories.graphics-3d.water", True) is None
        assert "neither shows" in TestDimensionsTest.stage_problem("G3D-027", "3d", "categories.graphics-3d.water", False)
        assert "shows its scene on the 3D stage" in TestDimensionsTest.stage_problem("G3D-004", "3d", "categories.graphics-3d.shadows", True)
        assert "is a test of 2D" in TestDimensionsTest.stage_problem("SPR-001", "2d", "categories.sprites.basics", True)

    def test_the_checks_name_a_missing_or_wrong_dimension_and_a_section_that_drifts(self):
        assert "needs a" in TestDimensionsTest.problem("SPR-001", None, "categories.sprites.basics")
        assert "needs a" in TestDimensionsTest.problem("SPR-001", "3D", "categories.sprites.basics")
        assert "uses no module of 3D" in TestDimensionsTest.problem("STR-001", "3d", "categories.stress.many-sprites")
        assert "uses a module of 3D" in TestDimensionsTest.problem("STR-008", "2d", "categories.stress.many-bodies-3d")
        assert TestDimensionsTest.problem("STR-008", "3d", "categories.stress.many-bodies-3d") is None
        catalog = (
            "catalog.sections = {\n    {id = 'graphics-2d', title = 'Graphics 2D', folders = {'sprites', 'graphics-3d'}},\n    {id = '2d-and-3d', title = '2D and 3D', folders = {'hybrid'}},\n}\n"
        )
        dimensions = {"sprites": {"2d"}, "graphics-3d": {"3d"}, "hybrid": {"both"}}
        assert TestDimensionsTest.section_problems(catalog, dimensions) == ['The section "Graphics 2D" holds "graphics-3d", whose tests are all of another dimension.']
