# Native integration fixture

Use a disposable Omarchy 4.6.2 test environment, never an existing personal
typing session. Build the Fcitx addon, add it as an optional input method, and
launch the synthetic fixture with `QT_IM_MODULE=fcitx qml6 tests/native_fixture.qml`.
Activate Omarchy Autocorrect for the fixture's focused text field.

First type `percaptive` without a space. Check that the inline preview reads
`perceptive`. Press Shift+Space and verify the literal spelling was inserted.
Clear the field, then type the following deliberately misspelled tokens into the normal field:

- `teh,` then Space
- `recieve` then Space
- `teh` then Shift+Space (literal commit)
- `teh.com` then Space (domain-like token bypass)

Expected committed text: `the, receive teh teh.com `.

Press Ctrl+2 in the fixture to focus its **synthetic** sensitive field; type
`teh` followed by Space. Expected: unchanged. The fixture records only a
boolean and character count for this field. Do not enter real passwords,
personal text or unrelated input into the test fixture.

Use Ctrl+1 to return to the normal field and verify the shell remains healthy.
