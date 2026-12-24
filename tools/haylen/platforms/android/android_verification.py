import re
import xml.etree.ElementTree
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.repository import Repository
from haylen.platforms.android.android_template import AndroidTemplate


@dataclass(frozen=True)
class AndroidVerification:
    """The dependency verification of the Gradle project of an app, which checks every artifact and every POM that Gradle downloads against its SHA-256. The template of the backend lists what the project of every app downloads, the libraries of Wear OS that the builds for watches take and the library of the desugaring of the core library of Java that a plugin turns on included, and the Android module of a plugin and the Wear OS module of a companion list what their own dependencies download in a `verification-metadata.xml` next to their build scripts, which the preparation joins into `gradle/verification-metadata.xml` of the project. The Android libraries of the engine SDK come from the local repository of the SDK, which the developer built, so the template trusts the group `dev.haylen`."""

    TEMPLATE = AndroidTemplate.FOLDER / "verification-metadata.xml"
    FILE = "gradle/verification-metadata.xml"
    PLUGIN_FILE = "verification-metadata.xml"
    NAMESPACE = "https://schema.gradle.org/dependency-verification"
    TAG = f"{{{NAMESPACE}}}"
    TEMPLATE_OWNER = "the Android template of Haylen"
    # The line of Gradle for each artifact that it refuses, such as "- core-1.0.aar (androidx.core:core:1.0) from repository Google" in a list or after "One artifact failed verification:".
    REFUSED = re.compile(r"(?:^\s*- |failed verification: )(\S+) \(([^:()\s]+):([^:()\s]+):([^()\s]+)\) from repository ", re.MULTILINE)
    # The configuration of the project whose resolution Gradle refused, such as "Dependency verification failed for configuration ':plugins:camera:releaseCompileClasspath'".
    CONFIGURATION = re.compile(r"Dependency verification failed for configuration ':plugins:([^:']+):")
    # The settings of the template, which the file of the project keeps as they are.
    SETTINGS = re.compile(r"   <configuration>.*?</configuration>", re.DOTALL)

    configuration: str
    # The SHA-256 of each artifact of each component, by group, name and version, with the owner that lists it.
    components: dict[tuple[str, str, str], dict[str, tuple[str, str]]]

    @staticmethod
    def read(path: Path) -> xml.etree.ElementTree.Element:
        try:
            return xml.etree.ElementTree.parse(path).getroot()
        except xml.etree.ElementTree.ParseError as error:
            line, column = error.position
            raise InvalidContributionError(
                f"The verification metadata `{Repository.shown(path)}` is no valid XML at line {line}, column {column}. Write it again with Gradle, as the guide of plugins describes."
            ) from error

    @staticmethod
    def of(modules: tuple[tuple[str, Path], ...]) -> AndroidVerification:
        """The verification of the project of an app whose plugins have the Android modules of their ids, from the template and the file of each module that has one."""
        configuration = AndroidVerification.SETTINGS.search(AndroidVerification.TEMPLATE.read_text(encoding="utf-8"))
        if configuration is None:
            raise BuildError(f"The verification metadata `{AndroidVerification.TEMPLATE}` has no configuration. Install a tooling whose template is whole.")
        verification = AndroidVerification(configuration=configuration[0], components={})
        verification.add(AndroidVerification.read(AndroidVerification.TEMPLATE), AndroidVerification.TEMPLATE_OWNER)
        for identifier, module in modules:
            path = module / AndroidVerification.PLUGIN_FILE
            if path.is_file():
                verification.add(AndroidVerification.read(path), f'the plugin "{identifier}"')
        return verification

    def add(self, root: xml.etree.ElementTree.Element, owner: str) -> None:
        """Adds the components of one file, and fails when two owners give one artifact different hashes."""
        for component in root.iter(f"{AndroidVerification.TAG}component"):
            key = (component.get("group", ""), component.get("name", ""), component.get("version", ""))
            artifacts = self.components.setdefault(key, {})
            for artifact in component.iter(f"{AndroidVerification.TAG}artifact"):
                name = artifact.get("name", "")
                hashes = artifact.find(f"{AndroidVerification.TAG}sha256")
                if hashes is None:
                    raise InvalidContributionError(
                        f'The verification metadata of {owner} lists the artifact "{name}" of "{":".join(key)}" without its SHA-256. Write the file again with Gradle and the option "--write-verification-metadata sha256".'
                    )
                value = hashes.get("value", "")
                known = artifacts.get(name)
                if known is not None and known[0] != value:
                    raise InvalidContributionError(
                        f'The verification metadata of {known[1]} and of {owner} give the artifact "{name}" of "{":".join(key)}" different SHA-256 values. Keep the one that the repository of the artifact publishes.'
                    )
                artifacts.setdefault(name, (value, owner))

    def text(self) -> str:
        """The file `gradle/verification-metadata.xml` of the project, with the components in a stable order."""
        lines = [
            '<?xml version="1.0" encoding="UTF-8"?>',
            f'<verification-metadata xmlns="{AndroidVerification.NAMESPACE}" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:schemaLocation="{AndroidVerification.NAMESPACE} {AndroidVerification.NAMESPACE}/dependency-verification-1.4.xsd">',
            self.configuration,
            "   <components>",
        ]
        for (group, name, version), artifacts in sorted(self.components.items()):
            lines.append(f'      <component group="{group}" name="{name}" version="{version}">')
            for artifact, (value, _) in sorted(artifacts.items()):
                lines += [f'         <artifact name="{artifact}">', f'            <sha256 value="{value}"/>', "         </artifact>"]
            lines.append("      </component>")
        lines += ["   </components>", "</verification-metadata>", ""]
        return "\n".join(lines)

    @staticmethod
    def explain(output: str, modules: tuple[tuple[str, Path], ...]) -> BuildError | None:
        """The error of a Gradle build that refused artifacts, which names each artifact and the plugins whose Android modules bring it, or none when the output holds no refusal of the dependency verification."""
        refused = sorted({(artifact, f"{group}:{name}:{version}") for artifact, group, name, version in AndroidVerification.REFUSED.findall(output)})
        if not refused:
            return None
        with_modules = dict(modules)
        projects = {project for project in AndroidVerification.CONFIGURATION.findall(output) if project in with_modules}
        owners = sorted(projects or AndroidVerification.declaring(refused, modules) or with_modules)
        listed = ", ".join(f'"{artifact}" of "{coordinates}"' for artifact, coordinates in refused)
        if not owners:
            return BuildError(f"Gradle refused artifacts that the project of every app downloads: {listed}. Haylen hit an internal error, so report it with this message.")
        plugins = ", ".join(f'"{owner}"' for owner in owners)
        return BuildError(
            f'Gradle refused artifacts that the Android module of the plugin {plugins} brings: {listed}. Add their SHA-256 to `{AndroidVerification.PLUGIN_FILE}` next to the build script of the module, which Gradle writes with the option "--write-verification-metadata sha256", as the guide of plugins describes.'
        )

    @staticmethod
    def declaring(refused: list[tuple[str, str]], modules: tuple[tuple[str, Path], ...]) -> set[str]:
        """The plugins whose build scripts name the group and the name of a refused artifact."""
        declaring = set()
        for identifier, module in modules:
            script = (module / "build.gradle.kts").read_text(encoding="utf-8")
            if any(coordinates.rsplit(":", 1)[0] in script for _, coordinates in refused):
                declaring.add(identifier)
        return declaring
