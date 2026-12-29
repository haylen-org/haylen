# 🧍 Test person

The plugin `test-person` presses, types and waits in an app as a person does, so an app tests itself. Every step follows the frames that the app played, never a time alone, so a busy machine only makes a test slower.

```lua
local person = require('test-person')

person.play(function()
    person.click(gui, 'save')
    person.wait('the saved task', function() return saved end)
end)
```

| Function | What it does |
| --- | --- |
| `person.play(steps)` | Runs the steps and quits the app. A step that fails stops the app with its sentence. |
| `person.wait(what, find)` | Waits until the function returns a value and returns it. |
| `person.expect(value, message)` | Fails with the message without a value. |
| `person.click(gui, id)` | Presses a control once it rests at its place. |
| `person.press(key, seconds)` | Holds a key for some seconds. |
| `person.type(gui, id, text)` | Types letters of ASCII into a field once it has the focus. |
