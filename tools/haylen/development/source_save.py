import dataclasses
from pathlib import Path

from haylen.core.errors.development_error import DevelopmentError
from haylen.core.file_suffix import FileSuffix
from haylen.core.staged_files import StagedFiles
from haylen.development.development_client import DevelopmentClient
from haylen.shaders.app_shaders import AppShaders


@dataclasses.dataclass(frozen=True)
class SourceSave:
    """A source that an app asked the development server to save, such as a material graph that an editor inside the app made, with the number that the answer names. The values come from the app as it sent them, so the save checks them before it writes."""

    client: DevelopmentClient
    number: object
    path: object
    text: object

    def write(self, folder: Path) -> None:
        """Writes the source into the folder of the app. An app on another device sends it, so only a material graph under `content/shaders` passes, whose path stays in that folder and names nothing hidden."""
        shaders = folder / "content" / "shaders"
        parts = self.path.split("/") if isinstance(self.path, str) else []
        named = parts[:2] == ["content", "shaders"] and len(parts) > 2 and not any(part.startswith(".") or not part or "\\" in part or ":" in part for part in parts)
        if not named or FileSuffix.of(self.path) != AppShaders.GRAPH or not isinstance(self.text, str):
            raise DevelopmentError(f'An app saves only material graphs, under a path such as "content/shaders/lava{AppShaders.GRAPH}".')
        target = folder / self.path
        if not target.resolve().is_relative_to(shaders.resolve()):
            raise DevelopmentError(f'The material graph "{self.path}" lies outside "content/shaders" of the app, so it was not saved.')
        try:
            StagedFiles.write(target, self.text)
        except OSError as error:
            raise DevelopmentError(f'The material graph "{self.path}" could not be written: {error.strerror}.') from error
