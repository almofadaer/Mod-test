# Build.geode

An in-game Geometry Dash mod development environment for Android.

## Planned features

- Project storage folder selection
- Optional GitHub repository synchronization
- Project manager: create, open, duplicate, and delete projects
- Code editor and visual drag-and-drop editor
- Remote Android64 builds using GitHub Actions
- Export compiled `.geode` artifacts to the configured folder

## Export Manager

The planned export flow is:

1. **Preparing** — validate required project files.
2. **Contacting GitHub** — verify the configured repository and request a build.
3. **Running Workflow** — monitor the GitHub Actions run.
4. **Downloading** — retrieve the generated `.geode` artifact.
5. **Exported!** — show the destination folder in-game.

GitHub authentication must be handled securely. No personal access token will be embedded in the mod or committed to this repository.

## Current status

The initial working mod popup has been renamed to Build.geode. Settings for project storage and GitHub integration are being introduced. The complete export pipeline is not implemented yet.
