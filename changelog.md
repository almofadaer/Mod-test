## v0.6.37

- Resized the bundled Geode mod icon to 336×336 before packaging.
- Added package verification to ensure the icon and changelog are present and the metadata version is correct.
- Removed the separate “Current version” section from the README; version history remains here.

## v0.6.36

- Restored the Geode version field to `6.2.0`, the exact value expected by the Geode 6.2.0 SDK. The SDK adds the leading `v` when validating the version.

## v0.6.35

- Attempted to normalize the Geode version metadata; the SDK validation showed that the leading `v` must not be included in `mod.json`.

## v0.6.34

- Added the 256×256 `logo.png` icon to the mod package.

## v0.6.33

- Rebuilt Preview to use the Visual Editor canvas coordinate space, preserving element positions and dimensions with uniform fit scaling.
- Preserved supported parent-child placement in the Preview canvas.

## v0.6.24

- Added a `Token` string setting to the Geode mod settings.

## v0.6.21

- Redesigned Visual Coding blocks with Scratch-inspired top sockets and bottom connector tabs.
