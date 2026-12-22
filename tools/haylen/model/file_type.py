from dataclasses import dataclass

from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution
from haylen.model.resolved_project import ResolvedProject


@dataclass(frozen=True)
class FileType:
    """A type of file that opens the app, which a `fileType` contribution declares and each backend registers with its system: its identifier, the name that people read, the extensions and the MIME types of its files, whether the app edits or only views them, and whether the app owns the type, which declares it to the system, or takes a type that the system or another app declares. The system hands the app each file as its `file` URL, which the engine publishes as `fileOpened`."""

    identifier: str
    name: str
    extensions: tuple[str, ...]
    mime_types: tuple[str, ...]
    editor: bool
    owned: bool

    @staticmethod
    def of(project: ResolvedProject) -> tuple[FileType, ...]:
        """The file types of the `fileType` contributions of a project, in the order their first owner gave them."""
        return tuple(FileType.read(contribution) for contribution in project.of_type(CoreContributions.FILE_TYPE))

    @staticmethod
    def read(contribution: MergedContribution) -> FileType:
        return FileType(
            identifier=str(contribution.field("identifier")),
            name=str(contribution.field("name")),
            extensions=tuple(str(extension) for extension in contribution.field("extensions", ())),
            mime_types=tuple(str(mime_type) for mime_type in contribution.field("mimeTypes", ())),
            editor=contribution.field("role", "viewer") == "editor",
            owned=bool(contribution.field("owned", False)),
        )
