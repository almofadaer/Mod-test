## v0.6.33

- Rebuilt Preview to use the Visual Editor canvas coordinate space, preserving element positions and dimensions with uniform fit scaling.
- Preserved supported parent-child placement in the Preview canvas.

## v0.6.24

- Added a `Token` string setting to the Geode mod settings with the requested export warning and Read and write permission reminder.

## v0.6.21

- Redesigned Visual Coding blocks with Scratch-inspired top sockets and bottom connector tabs.
- Widened the Visual Coding workspace by reducing the width of the Actions and Events palettes.

## v0.6.20

- Fixed the Visual Coding `+ Object` picker: object rows are now children of a `CCMenu`, so taps are dispatched and the standard button press feedback works.
- Kept the object list inside the existing compact scrollable picker.

## v0.6.19

- Fixed Boolean checkbox callback handling so the toggler's visual state is not toggled twice.
- Stopped adding Visual Coding Boolean/Object block creation to the element Undo history when no element data changes.
- Updated update-check and package-download User-Agent strings to use the installed mod version instead of a stale hard-coded version.

## v0.6.18

- Fixed the Alpha's UI Pack API include path to match the dependency package layout (the exported `include/` directory is flattened in `build/geode-deps/<mod-id>`).
- Kept Alpha's UI Pack v1.5.1 as a required dependency and retained the AdvancedScrollLayer workspace integration.

# Changelog

## v0.6.17
- Updated the target Geode version to 6.2.0.
- Added Alpha's UI Pack v1.5.1 as a required API dependency.
- Replaced the Visual Coding canvas with Alpha's AdvancedScrollLayer for clipped two-axis scrolling, inertia, and native zoom support.
- Moved zoom controls outside the scroll viewport so they remain fixed while navigating the workspace.


## v0.6.16
- Added a Boolean field block with a checkbox control.
- Added a compact, scrollable object picker showing elements on the current screen.
- Added `bool TARGET true|false` and `object TARGET SOURCE` script commands, including Preview event-handler support.


## v0.6.15
- Split Visual Coding into Actions (left) and Events (right) palettes.
- Replaced unavailable guessed zoom sprite frames with reliable text zoom controls.
- Added Preview execution for `event button_pressed INDEX` handlers and their following set/rename/visible/redirect commands.


## v0.6.14
- Added Zoom In/Zoom Out controls using Geometry Dash sprite frames.
- Made empty Visual Coding workspace space draggable for panning, in addition to dragging blocks.
- Added a `Button pressed` event declaration block to the Visual Coding palette.
- Updated Visual Coding command validation to accept event declarations.


## v0.6.13
- Replaced the click-to-add Visual Coding palette with draggable blocks that snap into a vertical command stack.
- Added block editing, deletion, reordering, and Script Editor synchronization.
- Fixed the Screen Manager cancel action compile error.
- Preserved existing project data when migrating to per-screen storage.

## v0.6.12
- Added a per-project Screen Manager with create, rename, delete, and screen switching.
- Added the `redirect SCREEN` script command.
- Added Script Editor help popup with command syntax.
- Added a Visual Coding block palette that writes to the same project script.
- Added Layer elements, parent relationships, and type-specific Preview nodes for Button, Text, Popup, Toggle, Dropdown, Slider, and Scroller.


## v0.6.11
- Preview now renders every visible element in its own layer.
- Added a Scroller element rendered with Geode ScrollLayer.

## v0.6.10

- Rebuilt the Inspector content as a clipped scrollable area.
- Resized long property labels to the available panel width so text and action buttons stay inside.
- Restored a visible Geometry Dash scrollbar for the Inspector.


## v0.6.9

- Replaced Undo and Redo text controls with Geometry Dash's native undo/redo sprites.
- Added native on/off checkbox sprites for each element's Visible property.
- Moved Inspector edit and visibility controls beside their corresponding property names.
- Added native edit and delete sprites to the Inspector, plus sprite buttons for Preview, Script Editor, and Back.

## v0.6.8

- Replaced the text-based Close button in the workspace header with Geometry Dash's standard X close-button sprite.

## v0.6.7

- Fixed trimming of real newline characters in the latest-version marker.
- Parse the semantic version without the leading Git tag `v`, while preserving the tag for release download URLs.

## v0.6.6

- Removed the unauthenticated GitHub Releases API call from Install Latest to avoid API rate-limit HTTP 403 responses.
- Added a plain-text latest-version marker fetched from raw.githubusercontent.com.
- Added clearer HTTP error details for version checks and release downloads.

## v0.6.5

- Added a real multiline Script Editor using the Geode 6.0.0 TextInput API.
- Added project-persistent script storage.
- Added a small command runner with validation.
- Added session Undo/Redo for element changes.
- Added the GitHub source link to mod metadata.

## v0.6.4

- Improved latest-release version checks and package download handling.
- Fixed the project list ScrollLayer positioning.


## v0.6.25
- Added Editor Export dialog and GitHub manifest upload.
- Uses the local Token setting to request the target repository's build.yml workflow.
- Documents target workflow requirements and permissions.


## v0.6.26
- Export now installs a reusable build-geode-export.yml workflow in the destination repository.
- Uploads the current project manifest and dispatches the generated workflow.
- The workflow generates a standalone Geode Android64 project, compiles its .geode, uploads an Actions artifact, and publishes a GitHub release.


## v0.6.27
- Fixed generated workflow expressions and Geode CMake configuration.
- Generated mods expose a bottom-menu button to open the exported layout.


## v0.6.28
- Fixed generated CMake setup for exported Android64 mods.


## v0.6.29
- Fixed CMakeLists generation in the remote export workflow.


## v0.6.30
- Fixed WebRequest timeout compilation error.


## v0.6.31
- Fixed asynchronous export request capture lifetime and generated C++ includes/string escaping.


## v0.6.32
- Moved Export into the always-visible bottom Editor toolbar and made the action more prominent.
