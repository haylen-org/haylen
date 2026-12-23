import argparse
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.content_arguments import ContentArguments
from haylen.content.release_package import ReleasePackage
from haylen.core.schema_validator import SchemaValidator
from haylen.extensions.tool_extension import ToolExtension
from haylen.extensions.tool_tasks import ToolTasks
from haylen.model.asset_profiles import AssetProfiles
from haylen.model.configuration import Configuration


class ContentPublishCommand(Command):
    PATH = ("content", "publish")
    HELP = "Publish the content of an app as the next generation of a channel of a publication tree for the content profile of a target, which a content server delivers to installed apps as an update, and hand it to the content publishers of the tool extensions of its plugins."
    # The channel that an app follows when `content.updates.channel` of `haylen.json` names none, as `AppConfig` of the engine reads it.
    CHANNEL = "stable"

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        ContentArguments.add_target(parser)
        Arguments.add_profile(parser)
        parser.add_argument(
            "--channel",
            help=f'The channel of the update, such as "beta", instead of the one that "content.updates.channel" of "haylen.json" names, which is "{ContentPublishCommand.CHANNEL}" for an app that names none, as the engine reads it.',
        )
        parser.add_argument("--output", required=True, help="The folder of the publication tree, which the content server serves as it is.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        target, profile = ContentArguments.profile(arguments, session)
        source = ReleasePackage.resolve(Arguments.app_folder(arguments), target, session.context, session.registry, arguments.profile)
        ContentPublishCommand.warn_formats(session, source, profile)
        tree = Path(arguments.output).expanduser()
        channel = arguments.channel or source.app.section("content").get("updates", {}).get("channel", ContentPublishCommand.CHANNEL)
        report = ContentArguments.releases(session).publish(source, profile, channel, tree)
        for extension in ToolExtension.of(source.plugins, source.contributions, "contentPublisher"):
            session.terminal.step(f'Publishing with the extension "{extension.name}" of the plugin "{extension.plugin.id}"')
            request = {"release": str(tree.resolve()), "channel": channel, "profile": profile}
            ToolTasks(session.context).run(extension, "contentPublisher", request, app=source.app, target=target.name, configuration=Configuration.RELEASE)
        return {"tree": str(tree.resolve()), "channel": channel, "profile": profile, "report": ContentArguments.report(session, report)}

    @staticmethod
    def warn_formats(session: CommandSession, source: ReleasePackage, profile: str) -> None:
        """Warns when the texture profiles of the app give the platforms of the content profile different formats, since every one of them downloads the content that this command publishes for one of them."""
        platforms = tuple(sorted({target.platform for target in session.registry.targets() if target.release_profile == profile}))
        differing = AssetProfiles.differing_formats(source.app.section("textures"), platforms)
        if differing:
            session.terminal.warning(
                f'The platforms {SchemaValidator.choices(platforms, "and")} download the same published content, and {SchemaValidator.choices(differing, "and")} of "textures.profiles" gives them different formats. This content holds those of "{source.package.platform}".',
                "Give those platforms the same formats, so every device reads the textures that it downloads.",
            )
