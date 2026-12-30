# Build.geode

An in-game Geometry Dash mod development workspace for Android.

## Current version

v0.6.33 — Rebuilt Preview to use the Visual Editor canvas coordinates and element dimensions.

## Included in this version

- Dedicated full-screen workspace and project manager.
- Persistent projects with a scrollable list and Edit action.
- Visual elements: Layer, Button, Text, Popup, Toggle, Dropdown, Slider, and Scroller.
- Per-project Screen Manager with create, rename, delete, and active-screen switching.
- `redirect SCREEN` script command.
- Visual Coding split into Actions and Events palettes; Button pressed event handlers execute their following commands in Preview.
- Boolean field blocks use a checkbox/toggler; object field blocks open a compact scrollable picker listing elements on the current screen, with working selectable menu buttons.
- Alpha's UI Pack `AdvancedScrollLayer` powers the Visual Coding workspace with clipped two-axis panning, inertia, and zoom.
- Zoom controls adjust the AdvancedScrollLayer zoom level.
- Parent/child relationships for elements inside Layers and ScrollLayers.
- Persistent element values and visibility.
- Multiline Script Editor backed by Geode TextInput.
- Project script persistence and command validation.
- Responsive, clipped Inspector with a visible scrollbar and controls kept inside the panel.
- Session Undo/Redo.
- Live Preview.
- Install Latest version marker and release download.

## Dependencies

- Geode 6.2.0 or newer in the 6.2.x line.
- Alpha's UI Pack v1.5.1 or newer.

## Known limitations

- The Script Editor runs Build.geode's small project-command language; it does not compile arbitrary C++ or Lua.
- Visual Coding provides draggable command blocks with Scratch-inspired top sockets and bottom connector tabs; the wider workspace supports panning, zoom, and vertical block sequencing, synchronized with the Script Editor.
- Button pressed event handlers execute in Preview only; they are not exported as runtime event hooks in a generated standalone mod.
- Preview uses native Cocos/Geode nodes where available; Popup and Slider are lightweight visual approximations, not full modal/control implementations.
- `redirect` changes the active editor screen and loads that screen's saved elements; it is not yet a runtime scene router for exported mods.
- Export uploads a project JSON manifest and dispatches `build.yml` in the selected repository. The target repository must provide a `workflow_dispatch` workflow that consumes `build-geode-export/*.json` and compiles/publishes the `.geode`; Build.geode does not itself compile arbitrary exported projects yet.
- Undo/Redo history is session-only.
- A successful release build is not proof of in-game runtime behavior; test it in Geometry Dash.


## v0.6.22
- Replaced the Visual Editor's vertical element list with a spatial canvas.
- Added persisted X/Y position and width/height, with default geometry for existing projects.
- Added direct canvas selection, dragging, and eight resize handles for the selected element.
- Updated the package download User-Agent to use the installed mod version.


## v0.6.23

- Fixed the Visual Editor canvas not receiving touch events by enabling one-by-one touch handling on the Editor page.
- Canvas taps can now reach element selection, drag, and resize-handle hit testing.


## v0.6.24

- Added the persistent `Token` string setting in the Geode mod settings, with the requested GitHub export warning and permission reminder.
- The token is a local user setting and is not added to the repository or packaged mod files.


## v0.6.25
- Added an Export button to the Visual Editor.
- Added Mod name, Mod author, GitHub Repository, and Sync to GitHub fields.
- Reads the local Token setting, uploads the current project manifest, then dispatches the target repository's `build.yml` workflow.
- The token is sent in HTTPS Authorization headers and is not written to exported project files.
- The target repository workflow must consume the manifest and build the `.geode`; a successful dispatch is not proof of a completed build.


## v0.6.26
- Complete remote Export flow: install the destination repository's build workflow, upload the current project's manifest, dispatch the workflow, generate a Geode project, compile an Android64 `.geode`, upload the artifact, and publish a release.
- The generated mod currently exports the active screen's visible elements as positioned UI nodes. Script execution and advanced widget interactions are not yet translated into native runtime behavior.


## v0.6.27
- Corrected generated workflow expressions and Geode CMake project setup for exported Android64 mods.
- Generated mods now add a Geometry Dash bottom-menu button to open the exported screen layout.


## v0.6.28
- Fixed the generated export project's Geode CMake setup.


## v0.6.29
- Corrected generated CMakeLists.txt using a complete Geode SDK project setup.


## v0.6.30
- Fixed a WebRequest timeout type mismatch that blocked Android64 compilation.


## v0.6.31
- Fixed asynchronous export request captures and generated source includes/string escaping.


## v0.6.32
- Moved Export into the always-visible bottom Editor toolbar and made the action more prominent.


## v0.6.33

- Rebuilt Preview around the same logical canvas coordinate space used by the Visual Editor.
- Preserved each visible element's saved X/Y position and width/height, scaling the canvas uniformly to fit the Preview panel instead of laying elements out as a vertical list.
- Kept parent-child placement relative to parent containers and sized preview controls from their saved element bounds.
