#!/bin/bash
# Runs the CarPlay UI tests of Haylen Music and Haylen Rides on the iPhone simulator that the first argument names, with the count of build jobs of the second, in the Simulator app of the Xcode whose version the third names. Only the menus of the Simulator app attach the CarPlay display of a simulator, so the simulator shows in that app, and every exit shuts down the simulator that this booted, while each run of the tests uninstalls its app and its runner.
set -euo pipefail
device=$1
jobs=$2
simulator="/Applications/Xcode_$3.app/Contents/Developer/Applications/Simulator.app"
if [ ! -d "$simulator" ]; then
  echo "::error::The Mac has no Simulator app of Xcode $3 at $simulator. Install that Xcode, or name the Xcode whose Simulator app attaches the CarPlay display in the input \"simulator-xcode\" of the CarPlay action."
  exit 1
fi
# The menus that the run chooses act on the one Simulator app that runs, so a Simulator app of another Xcode that runs stops the run, which leaves it running, since a person or another run may use it.
other=$(ps -axo comm= | grep -F "/Simulator.app/Contents/MacOS/Simulator" | grep -v -x -F "$simulator/Contents/MacOS/Simulator" || true)
if [ -n "$other" ]; then
  echo "::error::The Simulator app at $other runs, while the CarPlay tests need the one at $simulator. Quit it once nothing uses it."
  exit 1
fi
udid=$(xcrun simctl list devices available | grep -m 1 -F "    $device (" | sed -E 's/.*\(([0-9A-F-]{36})\).*/\1/' || true)
if [ -z "$udid" ]; then
  echo "::error::The Mac has no available simulator named \"$device\". Add it in the Devices and Simulators window of Xcode, or name another iPhone simulator in the input \"device\" of the CarPlay action."
  exit 1
fi

booted=0
captures=$(mktemp -d)
finish() {
  rm -rf "$captures"
  if [ "$booted" = 1 ]; then
    xcrun simctl shutdown "$udid"
  fi
}
trap finish EXIT
if ! xcrun simctl list devices booted | grep -q -F "$udid"; then
  xcrun simctl boot "$udid"
  booted=1
fi
xcrun simctl bootstatus "$udid" > /dev/null

# The Simulator app starts with the window of the simulator when it does not run yet, and otherwise ignores the arguments, so the run then asks for the window through its menu. The CarPlay display shows once the Simulator app attached it, which takes a few seconds after the menu marks its item. A capture of the display tells that it shows, and it goes into a file of a folder of its own, since the command saves a capture only into a folder that it may write.
open -a "$simulator" --args -CurrentDeviceUDID "$udid"
uv run --locked python "$(dirname "$0")/display.py" "$udid"
shown=0
answer=""
for _ in $(seq 60); do
  if answer=$(xcrun simctl io "$udid" screenshot --display=external "$captures/carplay.png" 2>&1); then
    shown=1
    break
  fi
  sleep 1
done
if [ "$shown" = 0 ]; then
  echo "::error::The CarPlay display of the simulator \"$device\" did not show within a minute of its attach in the Simulator app. The last capture of the display answered: $answer"
  exit 1
fi

for app in music-streaming ride-hailing; do
  uv run --locked haylen --verbose --jobs "$jobs" app test "samples/apps/$app" --target ios-simulator --device "$udid" --ui-test CarPlayTests
done
