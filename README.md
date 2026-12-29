# Build.geode

An in-game Geometry Dash mod development workspace for Android.

## Current version

v0.6.5 — multiline project Script Editor and editor history.

## Included in this version

- Dedicated full-screen workspace and project manager.
- Persistent projects with a scrollable list and Edit action.
- Visual elements: Button, Text, Popup, Toggle, Dropdown, and Slider.
- Persistent element values and visibility.
- Multiline Script Editor backed by Geode 6.0.0 TextInput.
- Project script persistence.
- Script commands:
  - `set INDEX VALUE`
  - `rename INDEX NAME`
  - `visible INDEX true|false`
- Script validation with line-specific error messages.
- Undo/Redo history for element changes in the current editor session.
- Live Preview (visual layout preview; not a full Geometry Dash runtime).
- Install Latest release check and download flow.

## Known limitations

- The Script Editor currently runs Build.geode's small project-command language; it does not compile arbitrary C++ or Lua.
- Sprite browsing, full event execution, a complete Export Manager, project packaging into a new `.geode`, and cancellable update UI still require implementation.
- Undo/Redo history is session-only; saved project data remains persistent.
- The release build is not proof of in-game runtime behavior; test it in Geometry Dash.
