# Build.geode

An in-game Geometry Dash mod development workspace for Android.

## Current version

v0.6.8 — replaced the text Close button with the standard Geometry Dash X close-button sprite.

## Included in this version

- Dedicated full-screen workspace and project manager.
- Persistent projects with a scrollable list and Edit action.
- Visual elements: Button, Text, Popup, Toggle, Dropdown, and Slider.
- Persistent element values and visibility.
- Multiline Script Editor backed by Geode 6.0.0 TextInput.
- Project script persistence and command validation.
- Session Undo/Redo.
- Live Preview.
- Install Latest version marker and release download.

## Known limitations

- The Script Editor runs Build.geode's small project-command language; it does not compile arbitrary C++ or Lua.
- Sprite browsing, full event execution, a complete Export Manager, project packaging into a new .geode, and cancellable update UI still require implementation.
- Undo/Redo history is session-only.
- Install Latest writes the downloaded package to the installed package path; verify in-game update behavior before relying on it.
- A successful release build is not proof of in-game runtime behavior; test it in Geometry Dash.
