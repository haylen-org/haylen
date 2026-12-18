#!/bin/bash
# Runs the CarPlay UI tests of Haylen Music and Haylen Rides on the iPhone simulator that the first argument names, with the count of build jobs of the second. Only the menus of the Simulator app attach the CarPlay display of a simulator, so the simulator shows in that app, and every exit shuts down the simulator that this booted, while each run of the tests uninstalls its app and its runner.
set -euo pipefail
device=$1
jobs=$2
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

# The CarPlay display shows once the Simulator app attached it, which takes a few seconds after the menu marks its item. A capture of the display tells that it shows, and it goes into a file of a folder of its own, since the command saves a capture only into a folder that it may write.
open -a Simulator --args -CurrentDeviceUDID "$udid"
uv run --locked python "$(dirname "$0")/display.py" "$device"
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
