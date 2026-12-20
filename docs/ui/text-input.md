# ⌨️ Text input

This guide explains how the text fields of the UI type through the native text input of each platform, and what each platform does. It is for developers who want to know why typing works the way it does, and for anyone who ports or debugs a platform host. The [UI guide](ui.md#text-entry) shows how an app uses text fields, and the [`haylen.ui` reference](../lua-api/ui.md#uitextfieldproperties) lists their keyboard options.

A text field of the UI does not read keys on its own. A hidden native field of the platform edits its text. So phones, tablets and TVs open their on-screen keyboard. Every platform brings its input methods for languages such as Japanese and Chinese, Linux through the input methods of IBus and Fcitx. The platforms with a native field also bring their dictation, emoji picker and native paste, copy and undo, and the autocorrection of their on-screen keyboards for a field that asks for it with `autocorrect`. The native field is hidden, so it never shows inline predictions, never completes or rewrites text and never corrects text on macOS: the system would change text that the user does not see. The UI still draws the field, its text, its selection and its caret.

The text input of the system is on only while something takes text: a text field of the UI that edits, a field of `input.editText`, or the plain keyboard of `window.setKeyboardVisible(true)`. In play, keys stay keys. So a held letter never opens the accent menu of macOS, and an input method never opens a composition window. Inside a field, the keys behave as in any field of the system, with the accent menu, dead keys and input methods. Only one text input of the platform reads each key, the native field of the platform or the text input of SDL, never both, so no keystroke types twice.

## How a field edits

When a text component of [`haylen.ui`](../lua-api/ui.md) takes the focus, the UI publishes the field to the platform. It sends these values:

- An id and a revision, a number that counts the changes the UI made.
- The text in UTF-8, and the selection in code points.
- The rectangles of the field and of its caret, in framebuffer pixels.
- The keyboard: text, multiline, number, decimal, phone, email, url, search or password.
- The label of the return key: default, done, go, next, search or send.
- The autocorrection, which is off by default, the capitalization and the length limit.
- The content type, such as a username, a new password, a one-time code or a postal code, so the password and autofill services of the system offer to fill the field and to keep what the person typed.
- The form of the field, a number that groups the fields that the system fills and keeps together, or `0` for a field of no form.
- The start of its window, the code point of a longer document where the text of the field starts, for a field that shows a window of the paragraphs of the document, or `0` for a field that shows its whole text.

The platform places its native field over the field of the UI and shows the keyboard. A field that the accept of a keyboard, a gamepad or a remote opens reaches the platform only once that press ends, as native controls act on the release. So the release never types into the keyboard of the system, such as the fullscreen keyboard of the Apple TV, which takes the select of the remote as a press of the key under its focus.

What the user types comes back as the whole text of the native field, its selection and the range that the input method composes. It comes with the revision that the native field last received. The UI applies it inside the ImGui callback of the field, on the frame thread, which keeps the undo history and the caret of the field right.

The revision grows only when the UI itself changes the field. That happens when a click moves the caret, when the length limit cuts the text, or when the app sets a new value. An edit made against an older revision answers a text that the field no longer shows. So the UI drops it, and the platform receives the new text instead. While the input method composes, the UI publishes nothing, so it never interrupts the composition. The UI underlines the composing text in the field.

Return, tab and escape of the native field arrive as actions:

- Submit reports `submit` and lets the field go. A return key labelled next moves the editing to the next text field of the form of the field, or to the next field outside every form, in the order the fields draw, as the keyboards of phones do. The native field keeps editing meanwhile, so the keyboard stays open. The last field of a form reports `submit` instead, which sends the form.
- Next, the tab of a hardware keyboard, moves the focus to the next control, like tab.
- Cancel brings back the text that the field had when it took the focus, and lets the field go.
- A keyboard that the user closed lets the field go and keeps its text on iOS, iPadOS and the web, where the system ends the editing with it. On Android the field keeps editing, as a native field keeps the focus, and back lets it go.

Once the person sends a form, the UI tells the platform with `submitForm`, and a system with a password or autofill service offers to keep what the fields of the form hold, such as a new account. A system without such a service does nothing. When the person picks a saved value for one field of a form, such as an account and its password, the system fills every field of the form that shows on the screen. Each value comes back as a `textAutofilled` event with the field and its whole new text, also for a field that was not editing, and it carries no selection or composition, since it replaces what the field held.

A platform with an edit menu of its own shows it for a field when the UI asks, with the commands that the field offers: cut, copy, paste and select all. The command that the person picks comes back as a `textCommand` event, which the UI carries out on the field. On Apple platforms the paste of the menu is the paste of the system, which pastes into the hidden native field and comes back as a `textEdited` event, since the system reads the clipboard without asking the person only for a paste that the person started in a control of the system. A platform without such a menu answers `unsupported`, as Windows and Linux do, and the UI shows its own menu.

The UI asks for the edit menu when a finger holds still on a word, which selects the word and points the menu at it, and when a right click lands on a field, which starts the editing, keeps a selection that it lands inside, places the caret anywhere else and opens the menu at the pointer. The menu offers cut and copy while the field selects text that is no secret, paste always, and select all while some of the text is not selected, and it hides once the text or the selection changes or the editing ends. The UI carries out cut, copy and select all on the field, and a secret field hands nothing to the clipboard. A paste that the UI carries out, from its own menu or from a `textCommand` event, reads the clipboard of the system at each paste, as [`system.clipboard`](../lua-api/system.md#systemclipboard) does, which may ask the person, as a browser does, and pastes the text over the selection once the system answers, while a read that the person refuses pastes nothing. A field of one line takes the text without its line breaks.

The menu of the UI is a row of commands over the selection for a finger, and a column of commands at the pointer for a right click, with the surface and the rows of the other menus. It draws above the GUIs, a press on it neither ends nor moves the editing, and a screen reader reaches each command as a button.

An action ends only the editing of its own field. The native field reports it after the person may have pressed another control already, such as the dismiss that the page sends when a tap on the next field takes the focus from the element that edited, so an action that arrives once its field no longer edits ends nothing and never takes the press of that control.

While a field edits, the keys it types belong to the field alone and never navigate. So Space types a space, and Enter starts a new line in a text area instead of pressing the field. Enter still submits a single line and Escape still cancels, as keys of the field. The gamepad buttons of `uiAccept` and `uiCancel` still end the editing. While a platform edits the field natively, the UI ignores the character events and editing keys that reach it for that field, so nothing types twice.

A finger ends the editing only with a tap outside the field, as in the forms of native apps. While a field edits, a finger that presses outside it decides nothing at the press, and the UI keeps the press from the controls. A finger that lifts before it travels past the slop of a drag is a tap. It reaches the UI as a press and a release where it lifted, which end the editing and press what the finger tapped, such as a button next to the field. A finger that travels past the slop scrolls the area under it, presses no control, and leaves the field editing with the keyboard open. A tap on another field moves the editing to it. The tapped field takes the focus a frame or two later, and the native field keeps editing until then, so the keyboard never closes in between, as it stays open when the focus moves between the fields of a native app. The mouse ends the editing at its press, as on desktops. A click that moves the mouse and presses at once, as a test tool, a pen or a remote desktop does, presses the control under it too: the UI hands the press to ImGui one frame after the mouse arrived, so ImGui hovers that control first, as it does for every touch. Otherwise an item that other items overlap, such as the surface of a sheet under its fields, would keep the hover of the place the mouse left and take the press.

The platform also reports the frame of the on-screen keyboard. When the keyboard would cover the focused field, every mounted GUI moves up together until the field shows above it, with a small margin. They never move past the top of the screen, and they move back when the keyboard closes. The platform reports the frame of the keyboard at every step of its animation, and the GUIs take each step in the next frame, so the field rides on the keyboard as it slides in and out instead of following it. When the focus moves to another field over a keyboard that stays, the GUIs glide to the place of the new field. While the keyboard shows, every area that scrolls, a `scroll`, a `collection`, a `textArea` and the body of a `dialog`, gains at its end the room that the keyboard covers of it, so a finger, the wheel or the focus scrolls what lies under the keyboard above it, as native apps do, and the content springs back within its end once the keyboard closes. A popup, such as the list of a `combo`, opens on the side of its anchor that has room above the keyboard. The engine publishes `keyboardShown`, with the frame in design units, and `keyboardHidden` on the [event bus](../lua-api/events.md).

### Typing without a field of the UI

The function `window.setKeyboardVisible(true)` of [`haylen.window`](../lua-api/window.md) opens the same native field without a text field of the UI. It is for apps that read typing themselves. The runtime turns the edits into the `character` events, and the `backspace`, `enter`, `tab` and `escape` key events, that a physical keyboard would send. A scene reads them through [`input.on`](../lua-api/input.md#inputontype-fn-options). Text inside an open composition types once the input method commits it. The text inputs of [`haylen.imgui`](../lua-api/imgui.md) use this plain keyboard too.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local window = require('haylen.window')

scene.push({
    typed = '',
    enter = function(self)
        window.setKeyboardVisible(true)
        input.on('character', function(e) self.typed = self.typed .. e.character end, {owner = self})
    end,
})
```

### One native input for every editor

The platform has one native text input, and the engine shares it between its editors and the plain keyboard, so none of them closes the keyboard of another. The class `platform::SharedTextInput` holds the input for every host, and these rules decide who has it:

- An editor holds the input from the moment it starts editing until it finishes. The editors are a text field of the UI, the field of `input.editText` and the plain keyboard that the UI opens for the text inputs of `haylen.imgui`.
- The plain keyboard of `window.setKeyboardVisible(true)` shows only while no editor holds the input. A call while a field edits leaves the field editing, and the plain keyboard opens once the field finishes, empty.
- The call `window.setKeyboardVisible(false)` closes the plain keyboard of the app. A field that edits meanwhile keeps its keyboard until it finishes, and then the keyboard closes.
- A field that finishes while the app wants the plain keyboard hands the input back to it. So a field that the player submits or leaves never closes a keyboard that the app opened.
- Every plain keyboard that opens starts with an empty field and a revision of its own. Calling `window.setKeyboardVisible(true)` again shows it again, such as after the player closed it.
- A text field of the UI and the field of `input.editText` take turns too: the field of the UI takes the input while it edits, and the field of the app gets it back once the UI lets go.

## Content types and forms

A field names what it holds with `contentType`, such as `username`, `password`, `newPassword`, `oneTimeCode` or the parts of an address, and the UI hands that type to the native field of the platform with the options of the field. So the password and autofill services of the system know which field takes a saved password, a code that arrived in a message or the address of the person.

A `form` groups the fields that draw inside it. Each field of a form reaches the platform with the id of its form, so the system fills the fields of one form together. When the person submits a field of a form, the UI sends the form to the platform with `TextInput::submitForm` at the end of the frame, after the fields on screen with the text that each one holds, so the system offers to keep what the fields hold, and the form reports `submit` to the app. Each value that the system fills in replaces the text of its field, which reports `change` as a field that the person edited does, and the field that edits keeps editing with the caret at the end of the new text.

```lua
local ui = require('haylen.ui')

ui.mount(ui.form{
    onSubmit = function(event) print('Signing in.') end,
    ui.textField{placeholder = 'Email', keyboard = 'email', contentType = 'username', returnKey = 'next'},
    ui.secretField{placeholder = 'Password', contentType = 'password', returnKey = 'go'},
})
```

## Touch editing

A finger edits the text of a field the way the system of the device does it, with handles and a loupe that the engine draws:

- A tap of a finger starts editing the field and places the caret under the finger. A finger held still on the field selects the word under it, which also starts editing a field that did not edit.
- The ends of a selection have handles. On Apple platforms each end is a line with a round knob, above the start and below the end. Elsewhere each end hangs a drop under its line, and the caret has a drop of its own after a tap.
- A finger that presses a handle drags the end it holds, from where it pressed, so the end never jumps to the finger. The area around the field never scrolls under a handle, and a tap on a handle never ends the editing.
- While a handle drags, a loupe over the line shows the text under the finger magnified, with the field as it draws, its selection and its caret. The loupe slides along the edges of the screen and shows under the handles when the line is too close to the top.
- Typing, a key and the mouse hide the handles, since the keyboard and the mouse took over the editing.

Each handle presses in an area at least as large as a touch target, whatever the size of its knob. The handles draw over the GUIs, under the popups and the messages, so a popup over a field covers its handles as it covers the field.

```lua
local ui = require('haylen.ui')

-- A tap places the caret, a finger held on a word selects it, and the handles drag the ends of the selection.
ui.mount(ui.column{
    ui.textField{value = 'The tide comes in twice a day'},
    ui.textArea{rows = 4, value = 'Nets dry on the stones of the pier until noon.'},
})
```

## Web

The page side of the web runtime, the `HaylenTextFields` of `engine/platform/web/haylen-page.js`, edits through fields of the browser, also in the [Worker mode](../tools/build.md#hosting-the-runtime), where it posts the edits to the worker:

- A hidden `<textarea>` edits text, text areas and every keyboard except passwords. A hidden `<input type="password">` edits passwords, and a hidden `<input>` edits a single line with a content type, since browsers offer their autofill on inputs alone.
- They are siblings of the canvas. On a desktop the element lies over the field, with framebuffer pixels scaled to the box of the canvas on the page, so input methods open their candidate windows next to the field. A phone or a tablet scrolls its page to show the caret of the element that has the focus, while the engine itself lifts the field over the keyboard, and the two would chase each other. So on a phone or a tablet the element lies at the top left of the visible viewport, as large as the field within it, follows the visible viewport and gives the browser nothing to show, and the page never scrolls while a field edits.
- They have opacity 0, a transparent caret and a font of 16 pixels, which keeps Safari on iOS from zooming into the page.
- The element gets `inputmode`, `enterkeyhint`, `autocapitalize`, `autocorrect`, `spellcheck` and `maxlength` from the options of the field, and `autocomplete` from its content type, such as `current-password`, `one-time-code` or `postal-code`, or `off` for a field of no content type.
- A page has no edit menu of the browser that a script opens, so `showEditMenu` answers `unsupported` and the UI shows its own menu. No script makes the browser paste into the element either, since browsers disable `document.execCommand("paste")` for the content of pages ([MDN](https://developer.mozilla.org/en-US/docs/Web/API/Document/execCommand#paste)). So the paste of the menu of the UI reads the clipboard through `navigator.clipboard.readText` at each paste, never a text that the page kept from an earlier paste, which may be stale, and the browser asks the person in its own way: Chromium answers once the person allows the page the `clipboard-read` permission, while Firefox and Safari answer each read only once the person picks the one item of a small paste menu that they show, unless the page itself wrote the text ([MDN](https://developer.mozilla.org/en-US/docs/Web/API/Clipboard_API#security_considerations)). A paste that the person starts in the element, with the shortcut of the keyboard or the clipboard of the on-screen keyboard, stays native and asks nothing ([MDN](https://developer.mozilla.org/en-US/docs/Web/API/Element/paste_event)).
- Each form of the UI is a hidden `<form>`, the `HaylenForms` of the page, with a hidden `<input>` for each field of the form on the screen, which holds the text and the `autocomplete` of its field, while the element of the field that edits joins the form through its `form` attribute. So the autofill of the browser and its password manager see the whole form. Browsers fill only the inputs that show, so the person picks a saved value for each field as it edits, and a value that a browser does fill into a hidden input reaches the app as a `textAutofilled` event. The method `submitForm` keeps the account of a form with a user name or an email and a password through `navigator.credentials.store` with a `PasswordCredential` where the browser has the Credential Management API, and sends the form with `requestSubmit` in every other case, whose default the page prevents. The form then leaves the page with its values, which tells the password manager that it went through, while a form that leaves the screen unsent leaves empty, so the browser offers to keep nothing.

A browser with the virtual keyboard API, `navigator.virtualKeyboard`, lays the keyboard over the page with `overlaysContent` and tells its rectangle on `geometrychange` as the keyboard starts to move. Another browser shrinks the visible viewport above the keyboard once it moved. Neither tells the steps of the animation of the keyboard. So the page glides the frame that it reports to the engine from where the keyboard was to where it stops over a quarter of a second, and the UI moves with that glide.

The element reports its text on `input`, its composition on `compositionstart`, `compositionupdate` and `compositionend`, and its selection on `selectionchange`. Enter of a single line, Tab and Escape become the submit, next and cancel actions. Paste, copy, cut and undo stay native.

The element stops the propagation of its key events, so the listeners of SDL on the window never apply a key twice. Any other element of the page that has the focus keeps its keys the same way. Examples are a field of an editor next to the canvas and a button of a plugin. The focus of elements never reaches SDL, which hears only the focus of the window. A key release still reaches SDL whenever its press did, even when an element took the focus in between, such as the field that a held Tab started editing. So no key stays held. The page forgets the pressed keys when the window loses the focus, where the engine releases them.

The canvas has a tab index, so a press on it would take the focus, but the engine decides when the editing of a field ends. So a press on the canvas never takes the focus from the element that edits. That covers the press that browsers send after a tap, which would otherwise close the keyboard that the tap just opened. A `blur` while the page keeps the focus means that the user left the field or closed the keyboard, which sends the dismissed action. The events `resize` and `scroll` of the `visualViewport` report the part of the canvas that the keyboard covers: everything below the visible viewport. The page measures the visible viewport and the canvas both from the top of the document, so a scroll of the page moves both alike.

Phone browsers open the keyboard only when an element takes the focus inside a user gesture, but the engine learns about a tap only on its next frame. So the engine publishes the rectangles and options of every text field on screen, with the slop of a tap in framebuffer pixels: the distance a press may travel before it scrolls instead. When a tap lands on a field, the page focuses the right element at once, in `pointerup`. A tap is a press that starts and ends on the field, travels less than the slop and shares the screen with no other finger, as the UI decides. So a swipe that scrolls a form and ends on a field never opens the keyboard. Desktop browsers take the same path, which gives them input methods as well.

The tap hands the element to the field it tapped at once, empty, while the field that edited keeps its text in the engine. The person may type before the engine edits the tapped field, which takes a few frames, more on a slow device. The element keeps those keys, and a return, tab or escape among them waits too. When the engine starts editing the field, the page puts what was typed in place of the selection of the field, with an open composition, and reports it, then applies the waiting action. So the first keys after a tap reach the field that the person tapped and never the field that edited before. When the engine does not edit the tapped field, the element lets go of the focus with what it held.

A field can also start editing outside a gesture: the app focuses it as its screen opens, or the focus of a keyboard, a gamepad or a remote opens it. On a desktop the page then focuses the element too, so the keyboard types at once. A phone or a tablet opens its keyboard for the element that takes the focus, and some browsers do so even outside a gesture, while a finger edits a field only once it taps it. So there the page focuses the element outside a tap on the field only while the keyboard is already open for a field, as when the return key labelled "next" moves the editing to the next field. A field that the app focuses on its own then edits without the keyboard, also right after the person tapped something else, such as the entry of a list that opens the screen of the field or a button that focuses it, and the next tap on the field focuses the element inside the gesture and opens it. The page counts as a phone or a tablet when its pointer is coarse and cannot hover, the same test that shows its turn screen. While the turn screen covers the app, no element of a field takes the focus, and the turn screen takes it from the element that has it, so the keyboard never opens over the turn screen, while the field goes on editing until the person taps it again.

The plain keyboard of `window.setKeyboardVisible` leaves key events to SDL and takes only the text. It has no field on screen to tap, and the engine opens it a frame after the tap that asked for it, outside the gesture. So a phone browser that opens its keyboard only for a focus inside a gesture, as Safari on iOS does, keeps it closed, and a text field of the UI is the reliable way to type there.

## Android

`HaylenActivity` adds the `HaylenTextInput`, two hidden `HaylenEditText` views with alpha 0, to the layout of the surface of the app, above the surface. The engine places the one that edits over the focused field, in window pixels. Each is an ordinary view of the activity, which GameActivity hosts, so it takes the focus and the keyboard like any field. Touches pass through them to the app, which places the caret itself.

The two views take turns, as the focus moves between the fields of a native form. A field that starts editing, or that asks for another keyboard or return key, goes to the view that the input method does not serve. That view takes the keyboard, the return key, the text and the selection of the field first, which the input method does not see, and then takes the focus. So the input method starts once on each field, on the field as it is. Each start closes the connection of the start before it, and a keyboard that reads a field through a closed connection guesses its state, such as a shift that stays on. While a field edits, a text that the engine replaces restarts the input once, as a native field does when its text is set, and a caret that moves reaches the keyboard as a move of the selection.

- Its `inputType` follows the keyboard, the capitalization and the autocorrection of the field. A field without autocorrection asks for no suggestions through `TYPE_TEXT_FLAG_NO_SUGGESTIONS`, the flag that Android offers for it, and a field with autocorrection asks for corrections through `TYPE_TEXT_FLAG_AUTO_CORRECT`. The flag tells the keyboard that the field needs no suggestions, and the keyboard decides what it shows. Some keyboards, such as Gboard, still show their strip of candidates, and a candidate that the person taps reaches the field as a commit of the input method, like any typed text.
- Its `imeOptions` carry the action of the return key, with `IME_FLAG_NO_EXTRACT_UI` and `IME_FLAG_NO_FULLSCREEN`. So the input method never covers the app with its own editor.
- Every call from the engine runs on the UI thread through `runOnUiThread`.
- After `afterTextChanged` and `onSelectionChanged`, once the input method finishes its batch of changes, the field sends its text, selection and composing span through JNI. The method `onEditorAction` sends the submit action.

The field keeps the editing of Android: the composition of input methods, the suggestions and autocorrection of a field that asks for them, the clipboard, and the length limit through an input filter that counts code points. The input method places its candidates next to the field of the UI, since the hidden field lies over it. GameActivity also offers GameTextInput, an input connection on the surface of the app, which the engine leaves unused. It knows neither where the field is nor its length limit, and it leaves the keys of hardware keyboards out of the text.

The hidden views stay out of autofill. A `HaylenAutofill` view over the surface shows the autofill service of the system the fields on the screen that belong to a form or have a content type, as virtual views at their places with their current text and the hints of Android, such as `password`, `newPassword` and `smsOTPCode`. A field of a form that starts editing tells the service with `notifyViewEntered`, and the service shows its saved values in its own list under the field, since the keyboard serves a hidden view that autofill does not see. What the person types reaches the service with `notifyValueChanged`, and `submitForm` ends the session with `commit`, so the service offers to keep the values. The service fills every field of the form at once, and each value reaches the app as a `textAutofilled` event. A device without an autofill service, such as many TVs, has no `AutofillManager`, and its fields fill nothing.

The edit menu of the system is the floating `ActionMode` of Android, anchored to the target that the UI names, with the titles of Android for cut, copy, paste and select all. The command that the person picks goes back through `HaylenEditMenu` as a `textCommand` event, and the menu closes.

While the field edits, it has the focus. So the keys of hardware keyboards type into it, and tab, escape and return become actions. The keys that it leaves reach the app, and touches and the sticks of controllers always reach the app. GameActivity focuses its surface whenever its window gains the focus, such as after a dialog or the notification shade. The surface declines the focus while a text field over the app has it, so the field keeps its keyboard.

The activity uses `adjustNothing`, so the keyboard lies over the app without resizing it. Its insets listener reports the insets of the input method as the keyboard frame, exactly as Android gives them, as native apps that follow the keyboard with `adjustResize` or the padding of the input method do. The insets of the window take the place where the keyboard stops as soon as it starts to move, so while the keyboard moves, the `HaylenKeyboardMotion` of the activity, a callback of the insets animations, reports the insets of each step of the animation instead, and the insets where the keyboard stopped once it ends. When the device turns, Android reports the input method as hidden for a moment and then shows it again with its normal show animation, while it freezes the display and plays its rotation animation. So the app sees the keyboard height fall to 0 and rise again, and the UI lowers the field and lifts it again with it. On a fast device all of this happens behind the frozen display and the rotation animation, and on a slow device the rise can show inside the rotation animation. A keyboard that hides while a field edits, with its own button, with the back button or for a turn of the device, leaves the field editing, as a native field keeps the focus. A press on the field shows the keyboard again, and a turn shows it again by itself. Back, once the keyboard is hidden, sends the dismissed action, so back never leaves the app while a field edits. A field that only moves never brings the keyboard back. Android 11 and later report the insets of the input method for a window that draws edge to edge. Android 8.1 to 10 may not report them with `adjustNothing`, and there the UI does not move above the keyboard.

Android 16 and 17 have a defect that can leave the keyboard off the screen after the display turns while it shows. The input method service and the window manager still hold the keyboard as shown, and the field goes on editing with its caret, but the window of the keyboard stays transparent, so nothing types. It happens when the app finishes its first frame at the new size after the window manager has already handed the app the keyboard for the turn, so it comes more often when the window of the app takes longer to draw at its new size. A plain native `EditText` in an activity of its own loses the keyboard the same way, on the Android 17 emulator and on real Pixel phones with Gboard, often on Android 17 and now and then on Android 16, while a Galaxy S25 with Android 16 and the Samsung keyboard kept it through every turn of the same check. The keyboard comes back when the person presses back and taps the field again. The defect belongs to Android, so the engine does not hide it or work around it, and the UI tests skip the part of a test that types after a turn on Android 16 and 17, as [Testing](../tools/testing.md#android) describes.

## iOS, iPadOS, tvOS and Mac Catalyst

The runtime adds a hidden `UITextField` for single lines and a hidden `UITextView` for text areas to the root view. It places them over the field in points, with alpha 0, so touches still reach the view of the app.

- They get `keyboardType`, `returnKeyType`, `secureTextEntry`, `autocorrectionType`, `spellCheckingType` and `autocapitalizationType` from the field. Autocorrection offers its words in the bar of the keyboard.
- They get `textContentType` from the content type of the field, so the keyboard offers the passwords, codes and addresses of the system. Before iOS and tvOS 17, UIKit has no content type for the expiry and the security code of a card, and those fields get none.
- On iOS, iPadOS and visionOS, `showEditMenu` presents the edit menu of the system through a `UIEditMenuInteraction` of the root view, which points at the target. UIKit gathers the commands of the menu from the first responder, so the hidden view offers the commands of the field alone while the menu shows, and the menu keeps the titles and images of the system in the language of the person. Cut, copy and select all reach the UI as `textCommand` events. Paste stays the command of the system, which UIKit sends to the hidden view, so the system pastes into it as a paste with the keyboard does and the text reaches the UI as a `textEdited` event. UIKit asks the person to allow a read of the pasteboard that no control of the system started ([`UIPasteboard`](https://developer.apple.com/documentation/uikit/uipasteboard)), which a paste that the engine carried out would be. The menu shows only for the field that edits, and `showEditMenu` answers `unsupported` for any other field, so the UI shows its own. UIKit presents no edit menu of an app on tvOS and Mac Catalyst, so `showEditMenu` answers `unsupported` there too.
- Every other field of a form on the screen has a hidden `UITextField` of its own with its content type and its text, so the password and autofill services of the system see the whole form. A value that the system fills into one of them reaches the UI as a `textAutofilled` event. A form that `submitForm` sends leaves the root view with its values, which the system reads as a sent account and offers to keep, while a form that leaves the screen unsent leaves empty.
- Smart quotes, dashes and insertion, inline predictions, math completion and the writing tools stay off, since they change text inside the hidden field.
- The editing changed event and `textFieldDidChangeSelection`, or their equivalents of the text view, send the text, the selection and the `markedTextRange` of the input method. The runtime converts them from UTF-16 offsets to code points.
- Return sends the submit action. Tab and escape of a hardware keyboard send next and cancel. A field that stops editing on its own sends the dismissed action.
- When the editing moves between a single line and a text area, the view of the new field becomes the first responder directly, which ends the editing of the other view without a dismissal and keeps the keyboard open.
- `UIKeyboardWillChangeFrameNotification` reports the keyboard frame. It tells where the keyboard stops with the duration and the curve of its animation, so the runtime animates a hidden view of the root view to that frame with the same duration and curve and reports the frame of its presentation layer at every refresh of a display link until the animation ends. SDL shows no keyboard of its own, since the runtime starts no text input of SDL on UIKit.

On tvOS, the text field presents the fullscreen keyboard of the system, and a text area edits in a text field too. Mac Catalyst uses the same path as iOS, with the keyboard of the Mac.

## macOS

While a field edits, an invisible `NSTextView` over it is the first responder of the window. It brings marked text, dead keys, the accent menu of a held key, the emoji picker and dictation. It is the only text input of the window: the runtime never starts the text input of SDL on macOS, which would read every key a second time and open the accent menu in play.

- Spelling correction, grammar checks, text replacement, completion, inline predictions, math completion and the writing tools stay off for every field. The view is invisible, so the correction panel and the predictions would change text that the user cannot see.
- The Edit menu of the app gives it Undo, Redo, Cut, Copy, Paste, Delete and Select All, with their Command shortcuts. The text system of AppKit adds the moves by word, line and document with Option and Command.
- The selector `insertNewline:` submits a single line, `insertTab:` moves on, and `cancelOperation:` cancels.
- Clicks pass through it to the view of the app, which places the caret itself. When the editing ends, the view of the app becomes the first responder again.
- Password fields accept only Roman input sources, like the secure text fields of the system.
- The view gets `contentType` from the content type of the field, so the password and autofill services of the system offer to fill it. Every other field of a form on the screen has a hidden `NSTextField` of its own, or an `NSSecureTextField` for a password, with its content type and its text, and a value that the system fills into one of them reaches the UI as a `textAutofilled` event. A form that `submitForm` sends leaves the view of the app with its values, which the system reads as a sent account and offers to keep, while a form that leaves the screen unsent leaves empty.
- The method `showEditMenu` opens an `NSMenu` under the target with the commands of the field that edits, and answers `unsupported` for any other field or for a command that the main menu of the app lacks, so the UI shows its own. Its items take their titles from the items of the main menu of the app with the same actions. Cut, copy and select all reach the UI as `textCommand` events. Paste is the `paste:` action of AppKit on the view, which pastes into it as Command-V does, and the text reaches the UI as a `textEdited` event, since macOS reads the general pasteboard without asking the person only for a paste that the person started ([`NSPasteboard.AccessBehavior`](https://developer.apple.com/documentation/appkit/nspasteboard/accessbehavior-swift.enum)). AppKit tracks the menu in a loop of its own, so the menu opens once the frame that asked for it ended, and the app goes on playing its frames meanwhile.

## Windows and Linux

Neither platform has a native field, so the UI edits the text itself. The runtime starts the text input of SDL when a field starts editing or the plain keyboard opens, and stops it when the editing ends, so keys pressed in play never reach an input method:

- Windows types through the text input of SDL, which turns `WM_CHAR` and the text that the input method commits into text events.
- Linux types through the text input of SDL, which reads the characters of the keyboard layout and the text that the input methods of IBus and Fcitx commit over D-Bus, such as Japanese, Chinese or Korean.
- The input method composes in a window of its own. The text input of SDL, `platform::sdl::TextInput`, hands SDL the line of the caret of the focused field with `SDL_SetTextInputArea`, so the composition window opens at the caret and the candidate list below the line, and the input method never covers the text being typed.
- The UI edits with Ctrl+A, Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+Z, Ctrl+Y and Ctrl+Shift+Z. It moves by word with Ctrl and the arrows, and to the ends of the line with Home and End.

## Complex scripts and right-to-left text

The UI draws the text of a field with the shaped layout of the engine. So a field shows joined Arabic letters, Indic conjuncts, the marks of every script and the bidirectional order of mixed text, as a label does. A password shows one bullet per character. ImGui still keeps the text, the undo history and the editing keys, but its own glyphs know no shaping or direction. So the field places the caret again by the shaped text.

The caret stops only between characters, never inside a letter with its marks, a conjunct or a ligature. In an empty field it stands before the placeholder, with the width of the caret as room between them, so it never touches the first letter of the hint. It stands on the side of the character it follows, which is the right side of a right-to-left letter. A selection across a change of direction covers every run it spans, which may lie apart on screen.

On every platform, a press puts the caret at the character under the pointer. A double press selects the word there, and a drag selects up to the pointer. Where the UI edits the text itself, on Windows and Linux, the left and right arrow keys move the caret one character the way they point on screen. The up and down arrow keys of a text area move it to the nearest character of the line above or below. Where a native field edits, the native field moves the caret with the keys, by the rules of the platform. The UI then draws the caret that the field reports.

A field lines its text up with the side where the direction of the UI starts, which is the right of a right-to-left interface. Each paragraph of the text reads in the direction of its first strong letter. A single line longer than the field scrolls toward the side it grows to. A text area wraps its long lines at its width and scrolls only up and down.

Some limits remain:

- On Windows and Linux, word jumps with a modifier key follow the reading order of the text rather than the order on screen. Home and End go to the start and the end of the line in reading order.
- Backspace deletes one code point, which removes the last mark of a letter before the letter itself.
- A caret at the boundary between a left-to-right and a right-to-left run has two places on screen. It stands on one of them: the side of the character it follows.

## From C++

The class `haylen::platform::TextInput` (`haylen/platform/TextInput.hpp`) is the protocol, and `Window::getTextInput()` returns the text input that the engine shares over the `haylen.platform.TextInput` service of the platform, as [One native input for every editor](#one-native-input-for-every-editor) describes. An editor calls `edit` when it starts or follows its field and `finish` when it ends, and `TextInput::getKeyboardField()` is the field of the plain keyboard.

- The method `edit(field)` starts or follows the editing of a `TextInput::Field`, `finish()` ends it, and `setVisibleFields(fields, tapSlop)` lists the fields on screen, each with its current text, with the distance in framebuffer pixels that a press may travel and still tap one.
- The method `submitForm(form)` tells the system that the person sent a form, `showEditMenu(field, target, commands)` shows the edit menu of the system over the target with a list of `TextInput::EditCommand`, and throws `core::ContractError` with `unsupported` where the system has no such menu, and `hideEditMenu()` hides it.
- A native platform answers with `TextEdited` events, which carry a `TextInput::Edit`, `TextAction` events with a `TextInput::Action`, `TextCommand` events with the `TextInput::EditCommand` that the person picked in the edit menu, `TextAutofilled` events with the field and the whole value that the system filled in, and `KeyboardChanged` events with the keyboard frame. The engine delivers them to the UI on the frame thread.
- A platform whose text input is not native, as on Linux, or that has none, leaves the typing to key and character events.
- The method `ui::Backend::getKeyboardOffset()` returns how far the UI moves up above the keyboard, a whole number of pixels of the screen. The GUIs lay out in the display and safe areas as they are, and `ui::Context::setKeyboardLift` moves what each GUI draws up by the offset, so the layout never changes while the UI moves and the field moves by exactly the offset. A node reports where it drew in `Component::getBounds()` and where it drew without the lift in `getUnliftedBounds()`, where the GUIs of its region lay out. The methods `getLiftedDisplayRect()` and `getLiftedSafeRect()` return the display and safe areas moved up by the offset, where what draws in the coordinates of the screen, such as popups, messages and the backdrop of a presentation, places itself.
