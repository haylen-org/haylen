import re
import socket

import pytest

from haylen.core.errors.development_error import DevelopmentError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.development.run_ports import RunPorts
from tests.development.development_fixture import DevelopmentFixture


class RunPortsTest:
    """The ports of two commands that play at the same time, where a server of the person or of another command listens on one address or on every address."""

    @staticmethod
    def listener(host: str, port: int = 0) -> socket.socket:
        return socket.create_server((host, port))

    def test_a_named_port_in_use_fails_with_the_option_that_picks_another(self, tmp_path, monkeypatch):
        terminal = DevelopmentFixture(tmp_path, monkeypatch).context.terminal
        for host in ("127.0.0.1", "0.0.0.0"):
            with RunPortsTest.listener(host) as taken, RunPorts(terminal) as ports:
                port = taken.getsockname()[1]
                with pytest.raises(DevelopmentError, match=re.escape(f'The run cannot listen on port {port}, which something else on this machine uses. Stop it, or pick another port with "--port".')):
                    ports.take("the run", "--port", port, 8000)
        with socket.socket(type=socket.SOCK_DGRAM) as taken, RunPorts(terminal) as ports:
            taken.bind(("0.0.0.0", 0))
            port = taken.getsockname()[1]
            with pytest.raises(DevelopmentError, match=f"The server cannot listen on port {port}"):
                ports.take("the server", "--server-port", port, 7400, datagrams=True)
        with RunPorts(terminal) as ports, pytest.raises(InvalidOptionError, match=re.escape('"--port" takes a port from 1 to 65535, not 70000')):
            ports.take("the run", "--port", 70000, 8000)

    def test_a_named_address_that_is_not_of_this_machine_fails_before_anything_builds(self, tmp_path, monkeypatch):
        terminal = DevelopmentFixture(tmp_path, monkeypatch).context.terminal
        for host in ("192.0.2.1", "http://127.0.0.1", "phone.invalid"):
            with pytest.raises(InvalidOptionError, match=re.escape(f'The option "--host" names "{host}", which is no address of this machine.')):
                RunPorts(terminal, host=host)
        with RunPorts(terminal, host="127.0.0.1") as ports:
            assert ports.take("the run", "--port", 0, 8000) > 0

    def test_a_second_command_takes_the_next_free_port_while_the_first_one_still_builds(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        usual = DevelopmentFixture.free_port()
        with RunPorts(fixture.context.terminal) as first, RunPorts(fixture.context.terminal) as second:
            assert first.take("the debugger", "--debugger-port", None, usual) == usual
            assert fixture.output.getvalue() == ""
            port = second.take("the debugger", "--debugger-port", None, usual)
            assert usual < port <= usual + RunPorts.NEXT
            assert f"Port {usual} is in use, so the debugger takes port {port}." in fixture.output.getvalue()

            # The server of the command listens on the port once the command lets go of it.
            second.release()
            RunPortsTest.listener("127.0.0.1", port).close()

    def test_a_run_on_the_address_of_a_device_keeps_its_port_from_a_second_run_of_the_app(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        usual = DevelopmentFixture.free_port()
        monkeypatch.setattr("haylen.development.development_record.DevelopmentRecord.listens", lambda record: record.host == "fd00::1")
        server = fixture.server()
        server.start("fd00::1", usual, None)
        with RunPorts(fixture.context.terminal, fixture.folder) as ports:
            assert ports.take("the run", "--port", None, usual) != usual
        server.close()

    def test_a_command_that_finds_no_free_port_fails_with_the_ports_that_it_tried(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        monkeypatch.setattr(RunPorts, "answers", lambda port: True)
        with (
            RunPorts(fixture.context.terminal) as ports,
            pytest.raises(DevelopmentError, match=re.escape('The run found no free port from 8000 to 8010. Stop what uses them, or pick another port with "--port".')),
        ):
            ports.take("the run", "--port", None, 8000)
