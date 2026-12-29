# Changelog

## v0.6.6

- Removed the unauthenticated GitHub Releases API call from Install Latest to avoid API rate-limit HTTP 403 responses.
- Added a plain-text latest-version marker fetched from raw.githubusercontent.com.
- Added clearer HTTP error details for version checks and release downloads.


## v0.6.5

- Added a real multiline Script Editor using the Geode 6.0.0 TextInput API.
- Added project-persistent script storage.
- Added a small command runner with validation:
  - set INDEX VALUE
  - rename INDEX NAME
  - visible INDEX true/false
- Added session Undo/Redo for element changes.
- Added the GitHub source link to mod metadata.

## v0.6.4

- Improved latest-release version checks and package download handling.
- Fixed the project list ScrollLayer positioning.
