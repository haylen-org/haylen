import sys
from pathlib import Path


class FakeServer:
    """A program that stands in for the dedicated server: it prints the words of its command line and answers its health checks, until it is ended or, as a test asks, until its first answer, after which it ends with a status of its own."""

    STATUS = 3
    LAST_WORDS = "The match is over."
    SOURCE = """#!{python}
import http.server
import sys

print(" ".join(sys.argv[1:]), flush=True)


class Health(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.end_headers()

    def log_message(self, *_):
        pass


server = http.server.HTTPServer(("127.0.0.1", int(sys.argv[sys.argv.index("--health-port") + 1])), Health)
"""
    PLAYS = "server.serve_forever()\n"
    ENDS = f'server.handle_request()\nprint("{LAST_WORDS}", flush=True)\nsys.exit({STATUS})\n'

    @staticmethod
    def write(program: Path, serving: str = PLAYS) -> Path:
        """Writes the program as one that the system starts by the interpreter of its first line."""
        program.write_text(FakeServer.SOURCE.format(python=sys.executable) + serving, encoding="utf-8")
        program.chmod(0o755)
        return program

    @staticmethod
    def write_broken(program: Path, code: str) -> Path:
        """Writes a program that never answers and only runs the code."""
        program.write_text(f"#!{sys.executable}\n{code}\n", encoding="utf-8")
        program.chmod(0o755)
        return program
