import re

from tests.support.engine_sources import EngineSources


class AnimationEnumsTest:
    """The loop modes and the interpolations of animation are the one `animation::Loop` and the one `animation::Interpolation` of the context `animation`, which the clips, players and animators of both dimensions share, so no other enum of the engine names the ways a clip plays at its ends or a value runs between two keys."""

    ENUM = re.compile(r"\benum (?:class )?(\w+)\b[^{;]*\{(.*?)\}", re.S)
    # The folders of the context that owns the shared enums.
    OWNERS = ("engine/include/haylen/animation/", "engine/src/animation/")

    @staticmethod
    def duplicates(text: str) -> list[str]:
        """The enums of a source whose values name loop modes, such as `Once` with `PingPong`, or interpolations, such as `Linear` with `Step` or `CubicSpline`."""
        found = []
        for match in AnimationEnumsTest.ENUM.finditer(text):
            body = re.sub(r"//[^\n]*", "", match.group(2))
            values = {value.split("=")[0].strip() for value in body.split(",") if value.strip()}
            if {"Once", "PingPong"} <= values:
                found.append(f'the enum "{match.group(1)}" of loop modes')
            if "Linear" in values and values & {"Step", "Stepped", "CubicSpline"}:
                found.append(f'the enum "{match.group(1)}" of interpolations')
        return found

    def test_no_enum_repeats_the_loop_modes_or_the_interpolations(self):
        problems = []
        for name, text in EngineSources.read().items():
            if name.startswith(AnimationEnumsTest.OWNERS):
                continue
            problems += [f'{name} declares {found}, which "animation::Loop" or "animation::Interpolation" already names.' for found in AnimationEnumsTest.duplicates(text)]
        assert problems == []

    def test_the_scan_finds_what_the_rule_forbids(self):
        source = """
            enum class Wrap : std::uint8_t { Loop, Once, PingPong };
            enum class Curve { Stepped, Linear = 2 };
            enum class Kind : std::uint8_t { Linear, Bezier, CatmullRom };
            enum class Mode { Restart, Yoyo };
        """
        assert AnimationEnumsTest.duplicates(source) == ['the enum "Wrap" of loop modes', 'the enum "Curve" of interpolations']
