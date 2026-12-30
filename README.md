# Build.geode

An in-game Geometry Dash mod development workspace for Android.

## Current version

v0.6.34 — Added the Build.geode icon to the packaged mod.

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
- Bundled `logo.png` icon, shown in the Geode mod interface.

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

## v0.6.34

- Added the 256×256 `logo.png` icon to the repository root so Geode packages it with the mod and displays it in the mod interface.

## v0.6.33

- Rebuilt Preview around the same logical canvas coordinate space used by the Visual Editor.
- Preserved each visible element's saved X/Y position and width/height, scaling the canvas uniformly to fit the Preview panel instead of laying elements out as a vertical list.
- Kept parent-child placement relative to parent containers.

## v0.6.32

- Moved Export into the always-visible bottom Editor toolbar and made the action more prominent.

## v0.6.31

- Fixed asynchronous export request captures and generated C++ source includes/string escaping.

## v0.6.30

- Fixed a WebRequest timeout type mismatch that blocked Android64 compilation.

## v0.6.29

- Corrected CMakeLists generation in the remote export workflow.

## v0.6.28

- Fixed the generated export project's Geode CMake setup.

## v0.6.27

- Corrected generated workflow expressions and Geode CMake project setup.

## v0.6.26

- Added remote export workflow generation and dispatch for Android64 builds. Generated exports currently cover visible elements on the active screen only.

## v0.6.25

- Added the Editor Export dialog and GitHub manifest upload.

## v0.6.24

- Added the persistent `Token` setting in Geode mod settings.

## v0.6.23

- Enabled one-by-one touch handling on the Visual Editor page.

## v0.6.22

- Replaced the Visual Editor's vertical element list with a spatial canvas and saved geometry.

## v0.6.21

- Redesigned Visual Coding blocks with Scratch-inspired sockets and connector tabs.

## v0.6.20

- Fixed the Visual Coding object picker menu buttons.

## v0.6.19

- Fixed Boolean toggler callback handling, Undo history behavior, and dynamic User-Agent versioning.

## v0.6.18

- Fixed the Alpha's UI Pack API include path and enabled AdvancedScrollLayer integration.

## v0.6.17

- Added Alpha's UI Pack v1.5.1 dependency and AdvancedScrollLayer workspace integration.

## v0.6.16

- Added Boolean and Object Visual Coding blocks.

## v0.6.15

- Split Visual Coding palettes and added Preview execution for button-pressed event handlers.

## v0.6.14

- Added Visual Coding zoom controls, workspace panning, and Button pressed event declaration.

## v0.6.13

- Added draggable Visual Coding blocks and fixed Screen Manager migration issues.

## v0.6.12

- Added Screen Manager, redirect command, Script Editor help, and initial Visual Coding palette.

## v0.6.11

- Added per-element Preview layers and Scroller support.

## v0.6.10

- Made Inspector responsive and scrollable with a visible scrollbar.

## v0.6.9

- Added native sprite controls for Undo, Redo, visibility, editing, deleting, Preview, Script Editor, and Back.

## v0.6.8

- Added the Geometry Dash close-button sprite.

## v0.6.7

- Fixed latest-version tag parsing.

## v0.6.6

- Improved update checks and release downloads.

## v0.6.5

- Added multiline Script Editor, project-persistent scripts, command validation, Undo/Redo, and source metadata.
