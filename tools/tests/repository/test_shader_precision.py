import re
from pathlib import Path

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class ShaderPrecisionTest:
    """The Vulkan driver of the Adreno 610 links no program whose code holds a function with a parameter of medium precision, and names no reason, while it takes the same precision on locals, results and globals, as `docs/graphics/rhi.md` lists. The compiler keeps the precision of a parameter in the SPIR-V, so no shader writes one."""

    FUNCTION = re.compile(r"^[ \t]*(?:(?:highp|mediump|lowp)\s+)?\w+\s+(\w+)\s*\(([^;{}()]*)\)\s*\{", re.MULTILINE)
    REDUCED = re.compile(r"\b(?:mediump|lowp)\b")

    @staticmethod
    def refused(sources: dict[str, str]) -> list[str]:
        """The functions with a parameter of medium or low precision, each after its file."""
        return sorted(f"{name}: {function}" for name, text in sources.items() for function, parameters in ShaderPrecisionTest.FUNCTION.findall(text) if ShaderPrecisionTest.REDUCED.search(parameters))

    def test_no_function_takes_a_parameter_of_medium_precision(self):
        sources = {name: (Repository.ROOT / name).read_text(encoding="utf-8") for name in TrackedFiles.names() if Path(name).suffix == ".glsl"}
        assert sources, "The repository holds no shader."
        refused = ShaderPrecisionTest.refused(sources)
        assert refused == [], (
            f"The driver of the Adreno 610 links no program with a function that takes a parameter of medium precision. Take the precision off the parameter and copy it into a local of medium precision instead: {refused}."
        )

    def test_a_parameter_of_medium_precision_is_found_beside_results_and_locals(self):
        text = "mediump vec4 shade(mediump vec4 color, float share) {\n}\nmediump vec4 tint(vec4 color) {\n    mediump vec4 tone = color;\n}\n"
        assert ShaderPrecisionTest.refused({"a.glsl": text}) == ["a.glsl: shade"]
