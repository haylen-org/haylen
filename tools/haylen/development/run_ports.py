import socket
from pathlib import Path

from haylen.core.errors.development_error import DevelopmentError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.terminal import Terminal
from haylen.development.development_address import DevelopmentAddress
from haylen.development.development_record import DevelopmentRecord


class RunPorts:
    """The ports of this machine that a command serves on, which it takes before it builds and holds until its servers listen, so a port that is in use shows at once and two commands that build at the same time never pick the same one. A port that the person names is taken as it is or fails. Without a name, the command takes the first free port from the usual one on, and says so when that is another one. An address that the person names with "--host" is checked at the same moment."""

    # How many ports after the usual one a command tries.
    NEXT = 10
    LAST_PORT = 65535
    # How long a server on this machine takes to accept a connection, since Windows takes seconds to tell that nobody listens.
    ANSWER_SECONDS = 0.25

    def __init__(self, terminal: Terminal, app: Path | None = None, host: str | None = None) -> None:
        """Takes the app that the command runs, whose other runs keep their ports, also those that listen only on the address of a device, and the address that the command names, which must be one of this machine."""
        if host is not None and not RunPorts.listens(host, 0):
            raise InvalidOptionError(
                f'The option "--host" names "{host}", which is no address of this machine. Name one of its addresses, such as "{DevelopmentAddress.EVERY_ADDRESS}" for every one, or leave the option out.'
            )
        self.terminal = terminal
        self.used = {run.port for run in DevelopmentRecord.running(app)} if app is not None else set()
        self.held: list[socket.socket] = []
        self.addresses = {DevelopmentAddress.EVERY_ADDRESS, host or DevelopmentAddress.EVERY_ADDRESS}

    def __enter__(self) -> RunPorts:
        return self

    def __exit__(self, *_: object) -> None:
        self.release()

    def take(self, owner: str, option: str, named: int | None, usual: int, *, datagrams: bool = False) -> int:
        """Returns the port that the owner, such as "the debugger", listens on, over UDP too when it asks for datagrams, and holds it. The port 0 names any free port."""
        if named is not None:
            if not 0 <= named <= RunPorts.LAST_PORT:
                raise InvalidOptionError(f'The option "{option}" takes a port from 1 to {RunPorts.LAST_PORT}, not {named}.')
            if self.hold(named, datagrams):
                return self.held[-1].getsockname()[1]
            raise DevelopmentError(f'{owner[0].upper()}{owner[1:]} cannot listen on port {named}, which something else on this machine uses. Stop it, or pick another port with "{option}".')

        last = min(usual + RunPorts.NEXT, RunPorts.LAST_PORT)
        for port in range(usual, last + 1):
            if self.hold(port, datagrams):
                if port != usual:
                    self.terminal.info(f"Port {usual} is in use, so {owner} takes port {port}.")
                return port
        raise DevelopmentError(f'{owner[0].upper()}{owner[1:]} found no free port from {usual} to {last}. Stop what uses them, or pick another port with "{option}".')

    def hold(self, port: int, datagrams: bool) -> bool:
        """Holds a port that nobody uses on the loopback address, on every address or on the named one, and tells whether it did. Some systems let a server on one address share the port of a server on every address, so each must be free."""
        if port in self.used or RunPorts.answers(port) or not all(RunPorts.listens(address, port) for address in self.addresses):
            return False
        try:
            if datagrams:
                with socket.socket(type=socket.SOCK_DGRAM) as probe:
                    probe.bind((DevelopmentAddress.EVERY_ADDRESS, port))
            self.held.append(socket.create_server((DevelopmentAddress.LOOPBACK, port)))
        except OSError:
            return False
        return True

    @staticmethod
    def listens(host: str, port: int) -> bool:
        """Tells whether a server of this machine can listen on a port of an address."""
        try:
            socket.create_server((host, port), family=socket.AF_INET6 if ":" in host else socket.AF_INET).close()
        except OSError, UnicodeError:
            return False
        return True

    @staticmethod
    def answers(port: int) -> bool:
        """Tells whether a server on this machine listens on a port."""
        with socket.socket() as probe:
            probe.settimeout(RunPorts.ANSWER_SECONDS)
            if port == 0 or probe.connect_ex((DevelopmentAddress.LOOPBACK, port)) != 0:
                return False
            # The system may give the probe the very port that it asks for, and then it connects to itself where nobody listens.
            return probe.getsockname() != probe.getpeername()

    def release(self) -> None:
        """Lets go of the ports for the servers that listen on them next."""
        for held in self.held:
            held.close()
        self.held.clear()
