# Build.geode

An in-game Geometry Dash mod development workspace for Android.

## Current version

v0.5.0 — workspace and editor reconstruction.

## Included

- Dedicated full-screen workspace opened from a Build button in the bottom menu.
- Blue workspace and editor pages.
- Persistent project list with a scrollable list and an Edit button on every project.
- Create projects with empty-name and duplicate-name validation.
- Visual element types: Button, Text, Popup, Toggle, Dropdown, and Slider.
- Persistent element data with backward compatibility for early v0.4.x records.
- Element selection, visibility toggle, sprite preset cycling, event toggle, and deletion.
- Undo and redo history for element changes during the current editor session.
- Script/content field editor for the selected element.
- Live Preview page with interactive preview elements.
- Export Manager fields for Mod Name, Description, Mod ID, and recommended GitHub Repository.
- Install Latest Build with progress and Cancel behavior.
- Versioned Android64 package name: almofadaer.mod-test-[version].geode.

## Notes

The Export Manager currently saves and validates project export metadata. It does not yet submit authenticated remote builds or package arbitrary projects into a new .geode. Live Preview is a UI preview, not a full Geometry Dash runtime.