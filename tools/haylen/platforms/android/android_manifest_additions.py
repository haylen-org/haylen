import xml.etree.ElementTree as ElementTree
from collections.abc import Mapping
from dataclasses import dataclass

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.frozen import Frozen
from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.android.android_contributions import AndroidContributions
from haylen.platforms.android.android_template import AndroidTemplate


@dataclass(frozen=True)
class AndroidManifestAdditions:
    """What the `android.manifest` contributions of the plugins add to one element of the manifest of the app, the application or the activity of the engine: its attributes, which join the attributes of the other owners of the element and fail with both owners on a value that contradicts one, and its children, each one element of XML that the plugins wrote."""

    element: str
    attributes: Mapping[str, str]
    children: tuple[str, ...]
    owners: tuple[str, ...]
    origins: tuple[str, ...]

    APPLICATION = "application"
    ACTIVITY = "activity"
    # The namespaces that the children of a contribution may use, which the manifest of the template declares.
    NAMESPACES = 'xmlns:android="http://schemas.android.com/apk/res/android" xmlns:tools="http://schemas.android.com/tools"'

    @staticmethod
    def of(product: ResolvedProduct, element: str) -> AndroidManifestAdditions:
        merged = product.primary.of_type(AndroidContributions.MANIFEST)
        if not merged:
            return AndroidManifestAdditions(element, {}, (), (), ())
        contribution = merged[0]
        fields = Frozen.thaw(contribution.field(element, {}))
        additions = AndroidManifestAdditions(element, dict(fields.get("attributes", {})), tuple(fields.get("children", ())), contribution.owners, contribution.origins)
        for child in additions.children:
            additions.parsed(child)
        return additions

    @property
    def described_owners(self) -> str:
        names = " and ".join(f'"{owner}"' for owner in self.owners)
        return f"the plugin {names}" if len(self.owners) == 1 else f"the plugins {names}"

    @property
    def roots(self) -> tuple[ElementTree.Element, ...]:
        """The children of the element as XML, each one under a root of its own."""
        return tuple(self.parsed(child) for child in self.children)

    def parsed(self, child: str) -> ElementTree.Element:
        """Reads a child, which fails when it is not one element of XML, since the manifest of the app could not hold it."""
        try:
            root = ElementTree.fromstring(f"<children {AndroidManifestAdditions.NAMESPACES}>{child}</children>")
        except ElementTree.ParseError as error:
            raise InvalidContributionError(
                f'The contribution "{AndroidContributions.MANIFEST}" of {self.described_owners} gives the {self.element} a child that is no element of XML ({error}). Write it as one element, such as "<meta-data android:name=\\"key\\" android:value=\\"value\\" />".'
            ) from error
        if len(root) != 1 or (root.text or "").strip() or (root[0].tail or "").strip():
            raise InvalidContributionError(
                f'The contribution "{AndroidContributions.MANIFEST}" of {self.described_owners} gives the {self.element} a child that holds {len(root)} elements or text beside its element. Give each element as a child of its own.'
            )
        return root

    def joined(self, owned: Mapping[str, tuple[str, str]]) -> dict[str, str]:
        """The attributes that the element takes from the plugins over the ones of `owned`, each with its value and the sentence that names its owner, which fails with both owners for a value of a plugin that contradicts one of them."""
        problems = [
            f'The attribute "android:{name}" is "{value}" for {self.described_owners}, while {owned[name][1]} gives "{owned[name][0]}".'
            for name, value in self.attributes.items()
            if name in owned and value != owned[name][0]
        ]
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidContributionError(f"The {self.element} of the manifest of the app takes values that contradict each other. Make them agree:\n{lines}")
        return {name: AndroidTemplate.xml(value) for name, value in self.attributes.items()}

    def lines(self, indent: str) -> str:
        """The children of the element, each line indented under the element."""
        blocks = []
        for child in self.children:
            text = child.strip("\n")
            margin = min((len(line) - len(line.lstrip()) for line in text.splitlines() if line.strip()), default=0)
            blocks.append("\n".join(f"{indent}{line[margin:]}" if line.strip() else "" for line in text.splitlines()))
        return "\n".join(blocks)
