from haylen.cli.commands.devices import DevicesCommand
from haylen.model.device import Device
from haylen.model.device_group import DeviceGroup


class DevicesCommandTest:
    """The command `haylen devices` shows the devices in the groups that the backends declare, so a backend from outside the repository brings its own."""

    @staticmethod
    def device(name: str, system: str) -> Device:
        return Device(identifier=name, name=name, kind="simulator", system=system, version="1.0", state="shutdown", targets=("target",))

    def test_groups_follow_the_order_the_backends_declare_and_join_by_title(self):
        declared = (DeviceGroup(title="Phones", systems=("Phone OS",)), DeviceGroup(title="Watches", systems=("Watch OS",)), DeviceGroup(title="Phones", systems=("Tablet OS",)))
        devices = [DevicesCommandTest.device("tablet", "Tablet OS"), DevicesCommandTest.device("phone", "Phone OS")]
        groups = DevicesCommand.groups(devices, declared)
        assert [(title, [device.name for device in members]) for title, members in groups] == [("Phones", ["tablet", "phone"])]
