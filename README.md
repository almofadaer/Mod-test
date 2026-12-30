# Build.geode

An in-game Geometry Dash mod development workspace for Android.

## Current version

v0.6.16 — added checkbox-based Boolean fields and a compact object picker to Visual Coding.

## Included in this version

- Dedicated full-screen workspace and project manager.
- Persistent projects with a scrollable list and Edit action.
- Visual elements: Layer, Button, Text, Popup, Toggle, Dropdown, Slider, and Scroller.
- Per-project Screen Manager with create, rename, delete, and active-screen switching.
- `redirect SCREEN` script command.
- Visual Coding split into Actions and Events palettes; Button pressed event handlers execute their following commands in Preview.
- Boolean field blocks use a checkbox/toggler; object field blocks open a compact scrollable picker listing elements on the current screen.
- Zoom controls and panning across the Visual Coding workspace.
- Parent/child relationships for elements inside Layers and ScrollLayers.
- Persistent element values and visibility.
- Multiline Script Editor backed by Geode 6.0.0 TextInput.
- Project script persistence and command validation.
- Responsive, clipped Inspector with a visible scrollbar and controls kept inside the panel.
- Session Undo/Redo.
- Live Preview.
- Install Latest version marker and release download.

## Known limitations

- The Script Editor runs Build.geode's small project-command language; it does not compile arbitrary C++ or Lua.
- Visual Coding provides draggable command blocks that snap into a vertical sequence and synchronize with the Script Editor. The Button pressed event block is currently a saved event declaration; event-trigger execution is not yet implemented.
- Preview uses native Cocos/Geode nodes where available; Popup and Slider are lightweight visual approximations, not full modal/control implementations.
- `redirect` changes the active editor screen and loads that screen's saved elements; it is not yet a runtime scene router for exported mods.
- Sprite browsing, full event execution, a complete Export Manager, project packaging into a new .geode, and cancellable update UI still require implementation.
- Undo/Redo history is session-only.
- UI sprite frames use Geometry Dash's built-in sprite sheet; text fallbacks remain when a frame is unavailable.
- Install Latest writes the downloaded package to the installed package path; verify in-game update behavior before relying on it.
- A successful release build is not proof of in-game runtime behavior; test it in Geometry Dash.
