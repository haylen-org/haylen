import re
from pathlib import Path

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class ShaderBlocksTest:
    """The materials of apps fill the uniform blocks of a shader package that the shader library does not own, so each of them keeps one slot and one size in every variant of its package, or the engine refuses the package. A block whose members depend on a feature of its variant belongs to the engine, which fills it by its slot, and says so with the prefix `haylen_`."""

    BLOCK = re.compile(r"\buniform\s+(\w+)\s*\{(.*?)\}", re.DOTALL)
    CONDITION = re.compile(r"^\s*#\s*(?:if|ifdef|ifndef)\b", re.MULTILINE)

    @staticmethod
    def changing(sources: dict[str, str]) -> list[str]:
        """The blocks without the prefix of the engine whose members depend on a condition, or on the declaration that a variant takes, each after its file."""
        found = set()
        for name, text in sources.items():
            declared: dict[str, str] = {}
            for block, members in ShaderBlocksTest.BLOCK.findall(text):
                first = declared.setdefault(block, " ".join(members.split()))
                if not block.startswith("haylen_") and (ShaderBlocksTest.CONDITION.search(members) or first != " ".join(members.split())):
                    found.add(f"{name}: {block}")
        return sorted(found)

    def test_a_block_that_changes_with_its_variant_belongs_to_the_engine(self):
        sources = {name: (Repository.ROOT / name).read_text(encoding="utf-8") for name in TrackedFiles.names("engine/shaders") if Path(name).suffix == ".glsl"}
        assert sources, "The folder engine/shaders holds no shader."
        changing = ShaderBlocksTest.changing(sources)
        assert changing == [], (
            f"The members of these uniform blocks depend on a condition, so their size differs between the variants of a package. Name a block that the engine fills with the prefix haylen_, or move the members that change into a block of their own: {changing}."
        )

    def test_the_rule_finds_the_blocks_that_change(self):
        sources = {
            "engine/shaders/2d/pane.glsl": "layout(binding=1) uniform pane_params {\n    vec4 look;\n#ifdef HAYLEN_MESH\n    vec4 form;\n#endif\n};\n",
            "engine/shaders/2d/plain.glsl": "layout(binding=1) uniform plain_params {\n    vec4 look;\n};\n#ifdef HAYLEN_MESH\nlayout(binding=2) uniform plain_mesh_params {\n    vec4 form;\n};\n#endif\n",
            "engine/shaders/3d/view.glsl": "#ifdef HAYLEN_STEREO\nlayout(binding=0) uniform view_params {\n    vec4 eyes[2];\n};\n#else\nlayout(binding=0) uniform view_params {\n    vec4 eye;\n};\n#endif\n",
            "engine/shaders/3d/fog.glsl": "layout(binding=0) uniform haylen_fog_params {\n#if HAYLEN_STEREO\n    vec4 eyes[2];\n#endif\n};\n",
        }
        assert ShaderBlocksTest.changing(sources) == ["engine/shaders/2d/pane.glsl: pane_params", "engine/shaders/3d/view.glsl: view_params"]
