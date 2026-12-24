import argparse
import http.client
import json
import urllib.error
import urllib.request
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.core.errors.development_error import DevelopmentError
from haylen.core.repository import Repository
from haylen.development.development_record import DevelopmentRecord
from haylen.development.development_server import DevelopmentServer


class AppCaptureCommand(Command):
    PATH = ("app", "capture")
    HELP = 'Capture the next frames of the GPU in an app that "haylen app run" or "haylen app serve" plays in development in another terminal, with the capture tool of its graphics API, and print the path of each capture file, which the apps write into their storage.'

    # The capture waits for the apps to answer and to end their captures, and a little longer for the server to answer.
    ANSWER_SECONDS = DevelopmentServer.CONSOLE_ANSWER_SECONDS + DevelopmentServer.GPU_CAPTURE_SECONDS + 5

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--frames", type=AppCaptureCommand.frames, default=1, help="Frames that the capture records, 1 by default.")
        parser.add_argument("--port", type=int, help="Port of the run that captures, which a command needs while two runs of the app play at the same time.")

    @staticmethod
    def frames(text: str) -> int:
        """Reads the number of frames of a capture, which is a whole number of at least 1."""
        if not text.isdigit() or int(text) < 1:
            raise argparse.ArgumentTypeError(f'The value "{text}" is no number of frames. Name at least 1 frame.')
        return int(text)

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        shown = Repository.shown(folder)
        record = AppCaptureCommand.find_run(folder, arguments.port, shown)
        frames = arguments.frames
        session.terminal.step(f"Capturing the next {frames} {'frame' if frames == 1 else 'frames'} of the GPU in the running app")
        results = AppCaptureCommand.request(record, frames, shown)
        if not results:
            raise DevelopmentError("No app is connected to the development server of the run. Wait until the app connects, which its log says, and capture again.")

        for result in results:
            if result.get("ok"):
                session.terminal.success(DevelopmentServer.capture_written(result))
            else:
                session.terminal.error(result.get("error", "The GPU capture failed."))
        if not any(result.get("ok") for result in results):
            raise DevelopmentError("No app wrote a GPU capture, and the errors above say why.")
        return {"results": results}

    @staticmethod
    def find_run(folder: Path, port: int | None, shown: str) -> DevelopmentRecord:
        """The run of the app on the named port, or the only one without a port."""
        runs = DevelopmentRecord.running(folder)
        if not runs:
            raise DevelopmentError(f'No run of the app `{shown}` serves its development server. Run it with "haylen app run {shown}" and capture while it runs.')

        ports = ", ".join(str(run.port) for run in runs)
        named = [run for run in runs if port in (None, run.port)]
        if not named:
            raise DevelopmentError(f"No run of the app `{shown}` serves its development server on port {port}. It plays on {ports}.")
        if len(named) > 1:
            raise DevelopmentError(f'More than one run of the app `{shown}` plays now, on the ports {ports}. Name the one that captures with "--port".')
        return named[0]

    @staticmethod
    def request(record: DevelopmentRecord, frames: int, shown: str) -> list[dict]:
        """Asks the development server of the run for the captures of its apps and returns what each app answered."""
        address = f"{record.address}{DevelopmentServer.GPU_CAPTURE_PATH}?token={record.token}"
        body = json.dumps({"frames": frames}).encode()
        request = urllib.request.Request(address, data=body, headers={"Content-Type": "application/json"}, method="POST")
        try:
            status, answer = AppCaptureCommand.answer(request)
            if status == http.client.OK:
                return answer["results"]
            refusal = answer["error"]
        except (OSError, http.client.HTTPException, ValueError, TypeError, KeyError) as error:
            raise DevelopmentError(AppCaptureCommand.ended(record, shown)) from error
        raise DevelopmentError(AppCaptureCommand.ended(record, shown) if status == http.client.FORBIDDEN else refusal)

    @staticmethod
    def answer(request: urllib.request.Request) -> tuple[int, dict]:
        """The status and the JSON of the answer of the server, which is on this machine, so no proxy of the environment stands between them."""
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        try:
            with opener.open(request, timeout=AppCaptureCommand.ANSWER_SECONDS) as response:
                return response.status, json.loads(response.read())
        except urllib.error.HTTPError as error:
            return error.code, json.loads(error.read())

    @staticmethod
    def ended(record: DevelopmentRecord, shown: str) -> str:
        """The message for a run whose server does not answer, or whose port something else took since."""
        return f'The development server of the app at `{record.address}` does not answer, so its run has ended. Run the app with "haylen app run {shown}" and capture while it runs.'
