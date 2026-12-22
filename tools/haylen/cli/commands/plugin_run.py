import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.schema_validator import SchemaValidator
from haylen.extensions.tool_extension import ToolExtension
from haylen.extensions.tool_tasks import ToolTasks


class PluginRunCommand(Command):
    PATH = ("plugin", "run")
    HELP = 'Run a command that a tool extension of a plugin of the app adds, with the words after "--" as its arguments, in the folder of the app. The plugins of the app resolve for the target, so the command receives the values of the parameters of its plugin there.'
    LAUNCH_ARGUMENTS = True

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("name", help='The name of the command, which the "commands" of a tool extension of a plugin declare.')
        Arguments.add_product(parser)
        parser.add_argument("--plugin", help="The plugin whose command runs, when several plugins of the app add a command of that name.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        product = session.pipeline.resolve(Arguments.request(arguments, session), build_sdk=False)
        extensions = ToolExtension.of(product.primary.plugins, product.primary.contributions, "command")
        found = [extension for extension in extensions if arguments.name in extension.commands]
        if arguments.plugin is not None:
            found = [extension for extension in found if extension.plugin.id == arguments.plugin]
        if not found:
            known = sorted({command for extension in extensions for command in extension.commands})
            listed = SchemaValidator.choices(known) if known else "none"
            raise InvalidOptionError(f'No plugin of `{product.app.origin}` adds the command "{arguments.name}" for "{product.target_name}". The commands of its plugins are {listed}.')
        if len(found) > 1:
            plugins = SchemaValidator.choices([extension.plugin.id for extension in found], "and")
            raise InvalidOptionError(f'The plugins {plugins} both add the command "{arguments.name}". Name the plugin with "--plugin".')
        extension = found[0]
        request = {"command": arguments.name, "arguments": list(arguments.launch_arguments)}
        result = ToolTasks(session.context).run(extension, "command", request, app=product.app, target=product.target_name, configuration=product.configuration)
        return {"plugin": extension.plugin.id, "extension": extension.name, "command": arguments.name, "result": result}
