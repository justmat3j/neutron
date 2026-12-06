# Neutron implementation plan

## Goal and boundaries

Neutron explores launching user-owned Windows GDK games on Linux. Minecraft titles are candidates, not verified support targets. Do not distribute game files, proprietary GDK components, or unofficial download helpers. Microsoft/Xbox authentication does not prove Store ownership and does not provide a supported Store download path on Linux. Imported game folders are user supplied; `.msixvc` extraction, Store downloads, licensing bypasses, and DRM circumvention are out of scope.

## Architecture decision (2026-12-04)

The requested rebuild replaces the initial Rust/GTK prototype with C++20, Qt 6 Widgets, and CMake. This is an explicit product direction and provides the requested Qt networking, XML, process, and settings APIs. Use small modules modeled on Prism Launcher's separation of application/UI, authentication, instance metadata, and process execution. This is an architectural reference, not a copy of Prism source.

- Qt 6 modules: Widgets, Network, Xml; CMake with C++20 and AUTOMOC.
- `src/auth`: asynchronous `QNetworkAccessManager` device code, OAuth polling/refresh, Xbox Live user token and XSTS. No password collection. Report HTTP status and parsed service errors without logging raw response bodies or tokens.
- `src/core`: instance records, `QSettings` per-instance metadata, and `MicrosoftGame.config` parsing via `QXmlStreamReader`.
- `src/runtime`: explicit Wine/Proton process adapter using `QProcess` argument vectors and per-instance `WINEPREFIX`. Runtime launch and injected account environment variables are experimental integration hooks; no GDK shim is included, so this is not a claim that GDK games can authenticate or run.
- Xodus is an optional external Store alternative. Neutron requires its own signed-in account before starting Xodus, then Xodus performs a separate Microsoft sign-in and license check. Current Xodus CLI supports download by product ID but has no version catalog command; Neutron requests its streaming download for the Minecraft for Windows product and does not bundle Xodus.
- `src/ui`: dense instance grid, account controls, device-code login, settings, and instance editor.
- Store refresh/session data below the user config directory. Restrict Unix permissions. Sign-out removes local state. The Entra client ID is fixed in the app as the public client ID.
- Instances live in the user data directory. Imported directories are referenced in metadata; game binaries stay outside the repository.

## Feasibility limits

Microsoft's public docs do not establish a native Store consumer download API for Linux. Xodus is the permitted optional Store alternative under the repository rules and remains experimental. It performs its own login, entitlement, and package operations; Neutron must gate entry on its account being signed in and must stop an active Xodus operation on sign-out. The current CLI has no version catalog command, so the first integration only requests the current Minecraft for Windows package by product ID. Wine/Proton compatibility is title- and version-specific and must be verified before any title is advertised as supported.

## Acceptance criteria

- Qt Widgets desktop shell with independent auth, instance, and runner modules.
- Device-code polling honors server interval, pending, slow-down, cancellation, and expiry; OAuth/XSTS errors reach the UI.
- Account state is kept in user config storage with owner-only permissions; sign-out removes it.
- Game config import reads TitleId, Identity fields, and executable without extracting packages.
- Process launch uses argument vectors, validated paths, an isolated prefix, and live stdout/stderr; Wine/Bottles behavior is optional and its absence is actionable.
- No Store downloader, unofficial package source, proprietary runtime, DRM circumvention, or claim of verified game support.

## Build and verification

Use an out-of-tree CMake build with Qt 6 Widgets, Network, and Xml development packages. The current environment has Qt 6.12 pkg-config modules but no CMake executable, so compilation cannot be verified here unless CMake becomes available. Do not add automated tests until the build system is established.
