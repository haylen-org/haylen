---
name: Bug report
about: Report something in Haylen that does not work as it should.
title: ''
labels: ''
assignees: ''

---

**What happens**

Describe the problem in a few short sentences.

**How to reproduce it**

List the steps that show the problem, such as:

1. Create an app with `haylen app new my-app`.
2. Run it with `haylen app run my-app --target android`.
3. See the error.

**What you expected**

Describe what should happen instead.

**Screenshots and logs**

Add screenshots, the error screen of the app or the log of the command, which `haylen` keeps in `build/logs`, when they help to explain the problem.

**System**

- The operating system and its version, such as macOS 26.1 or Ubuntu 24.04.
- The version of Haylen in `engine/VERSION`, or the commit you build from.
- The target, as `--target` names it: `player`, `server`, `macos`, `windows`, `linux`, `ios`, `ios-simulator`, `tvos`, `tvos-simulator`, `visionos`, `visionos-simulator`, `catalyst`, `android` or `web`, and what `haylen doctor --target <target>` shows.
- The graphics API, when the problem is in what the app draws, such as `metal`, `vulkan` or `webGpu`.
- The device, when the app runs on a phone, a tablet, a TV or a simulator.

**More context**

Add anything else that helps to understand the problem.
