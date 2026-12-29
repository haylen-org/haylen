# 🧊 Frozen apps

These apps are finished work that nobody edits: `match`, a 2D game that several people play over the network, and `planner`, an app with screens, a form, a sheet, an alert, two languages and saved data. Both use the frozen API alone, so a version of Haylen that breaks a finished app fails here.

Each app tests itself with the launch argument `check`, through the plugin `test-person`, which presses and types as a person does. The tests `FrozenAppsTest` of `haylen-lua-tests` play both on the headless platform, and `haylen app run engine/tests/data/frozen/planner -- check` plays one on any device.

A red test here means that the change of the engine is wrong, not the app. The API policy in `docs/tools/api-policy.md` says how to add something without breaking an app.
