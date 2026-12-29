import re


class VariantSet:
    """A small set of the variants of a shader source that still draws with each of its features, for the checks of a compiler that would take hours over all of them. Each tag `@variants` gives the program with the least of its features and the one with the most, and each tag of plain lit surfaces also one program for each choice of its groups. The stereo variants stay out, since HLSL of Direct3D 11 has no view index of a pass of two views."""

    TAG = re.compile(r"^@variants (\S+)(.*)$\n?", re.MULTILINE)
    # A feature that every variant of a tag takes stands alone or in parentheses, where a bar offers one of several, and a group in brackets may stay out.
    NEEDED = re.compile(r"\(([^)]*)\)|([^\s()]+)")
    GROUP = re.compile(r"\[([^\]]*)\]")
    CHOICE = "|"
    STEREO = "stereo"
    LIT = "lit"
    # The tags of lit surfaces with these features repeat the choices of the plain ones.
    REPEATED = frozenset({"additive", "shadows"})

    def __init__(self, source: str) -> None:
        self.source = source
        # The features of each chosen program beside its name, in the order of their tags.
        self.chosen: dict[tuple[str, tuple[str, ...]], None] = {}
        # The programs that also draw without any feature, each with one choice that the tag of that variant names, since a tag needs a group.
        self.plain: dict[str, tuple[str, ...]] = {}
        for program, groups in VariantSet.TAG.findall(source):
            self.add(program, groups)

    def add(self, program: str, groups: str) -> None:
        needed = []
        for grouped, alone in VariantSet.NEEDED.findall(VariantSet.GROUP.sub(" ", groups)):
            needed += [grouped] if VariantSet.CHOICE in grouped else (grouped or alone).split()
        if VariantSet.STEREO in needed:
            return

        choices = [[choice.split() for choice in group.split(VariantSet.CHOICE)] for group in VariantSet.GROUP.findall(groups)]
        choices = [kept for group in choices if (kept := [choice for choice in group if VariantSet.STEREO not in choice])]
        variants = [needed, needed + [feature for group in choices for feature in group[-1]]]
        if VariantSet.LIT in needed and VariantSet.REPEATED.isdisjoint(needed):
            variants += [needed + choice for group in choices for choice in group]
        if not needed and choices:
            self.plain[program] = tuple(sorted(choices[0][0]))
        for variant in variants:
            if variant:
                self.chosen[program, tuple(sorted(set(variant)))] = None

    def text(self) -> str:
        """The source with the tags of the chosen variants in the place of its own."""
        tags = [f"@variants {program} [{' '.join(choice)}]" for program, choice in self.plain.items()]
        optional = set(self.plain.items())
        tags += [f"@variants {program} {' '.join(f'({feature})' for feature in features)}" for program, features in self.chosen if (program, features) not in optional]
        body = VariantSet.TAG.sub("", self.source).rstrip()
        return "\n".join([body, "", *tags, ""])
