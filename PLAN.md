# Neutron implementation plan

## Goal

Build an open-source Linux compatibility tool that helps run Windows GDK-based games through Wine/Bottles, with particular attention to the Minecraft series. The README is currently the only product specification; this plan begins by turning that broad goal into a testable, legally supportable scope.

The product must support Microsoft account sign-in. GDK downloads must be obtained through the Microsoft Store only, and the download flow must be available only while the user is signed in. Neutron must not bundle GDK packages or fetch them from third-party or unofficial sources.

## Technology choice

**Recommended core language: Rust.** It offers native execution speed, memory-safe handling of paths and processes, and can produce a compact Linux application. Those properties fit a utility that discovers runtimes, configures prefixes, and launches games. Keep runtime integrations behind interfaces so the core remains testable and does not depend on unsafe assumptions about Wine internals.

Use Rust for the core and CLI first. Choose a GUI framework only after deciding whether a graphical interface is required. Avoid introducing a second implementation language unless a specific integration or packaging need justifies it.

## Phases

### 1. Define scope and feasibility

- Identify the intended users and supported Linux distributions, architectures, and desktop environments.
- Clarify what “Windows GDK” functionality Minecraft and other target games actually require, and distinguish Minecraft editions and launch paths.
- Define the first supported title/version and a reproducible success criterion; avoid claiming general GDK compatibility based on one game.
- Check the current Wine and Bottles capabilities and supported integration surfaces relevant to the target. Prefer documented interfaces and user-managed game/runtime installations.
- Verify whether Microsoft provides a supported Microsoft Store authentication and download flow usable by a Linux application for the required GDK components. Document account eligibility, ownership/licensing checks, Store availability, terms, and any technical limitations before designing the download feature.
- Choose an approved Microsoft sign-in flow and token storage approach. Neutron must never ask for or persist the user's Microsoft password.
- Record licensing, redistribution, account-authentication, and privacy constraints. Keep proprietary game/runtime components outside this repository.
- Decide whether the first release is CLI-only or includes a GUI, and write down the user workflow.

**Deliverable:** a short requirements and feasibility section in the README or a dedicated design note, with one narrow initial use case.

### 2. Establish the Rust project foundation

- Create a Rust package with a small, explicit module layout for configuration, runtime discovery, compatibility profiles, and launching.
- Select and document the minimum supported Rust toolchain, Linux targets, dependency policy, and release packaging approach.
- Add formatting, linting, and build checks to the project workflow once the repository hosting setup is known.
- Define structured errors and logging that avoid exposing tokens, credentials, or unnecessary personal paths.

**Deliverable:** a buildable skeleton and project contributor instructions, without game-specific claims.

### 3. Implement Microsoft sign-in and Store-only GDK acquisition

- Use a Microsoft-supported sign-in flow, preferably a system-browser flow where supported; keep credentials on Microsoft's sign-in surface and never collect passwords in Neutron.
- Store only the minimum tokens required, using an operating-system credential store where available; support sign-out and token revocation/clearing.
- Gate the GDK download action on a valid signed-in session and any required Store ownership or eligibility checks.
- Obtain GDK components only through a supported Microsoft Store path. Do not provide alternate mirrors, direct package URLs, bundled installers, or download bypasses.
- Verify package identity and integrity using metadata and mechanisms supplied by the supported Store flow; explain failures without logging secrets.
- If no supported Store path works for the target Linux environment, stop at a clear feasibility limitation and do not substitute an unofficial download mechanism.

**Deliverable:** a documented sign-in flow and, only if supported, an authenticated Microsoft Store download flow for the selected GDK component.

### 4. Implement runtime discovery and safe process orchestration

- Detect installed Wine and Bottles installations using documented paths and integration points; allow users to select an existing environment.
- Represent a runtime/prefix as typed configuration rather than a shell command string.
- Launch a selected executable with an argument vector, explicit working directory, and controlled environment.
- Check prerequisites and report missing runtimes, invalid paths, and unsupported architectures with actionable messages.
- Do not silently install dependencies or alter user prefixes; make any future setup action explicit and reversible.

**Deliverable:** a minimal tool that can inspect a configured runtime and launch a user-selected test executable safely.

### 5. Add a narrow GDK/Minecraft compatibility profile

- Based on Phase 1 findings, implement only the compatibility settings demonstrably needed by the first target.
- Keep title-specific settings isolated in named profiles, with provenance and version notes.
- Avoid binary patching, authentication workarounds, DRM circumvention, or redistributing proprietary components.
- Make profile application inspectable and reversible; explain each setting and surface unsupported combinations.

**Deliverable:** one documented, repeatable profile for the chosen title/version, if feasibility is confirmed.

### 6. Validate and document real-world behavior

- Test unit-level path/configuration handling and process argument construction.
- Add integration coverage using a harmless test executable or a user-provided test setup; do not require proprietary game files in CI.
- Maintain a manual compatibility matrix with distro, architecture, Wine/Bottles version, title/version, outcome, and known issues.
- Document installation, setup, launch, logs, troubleshooting, removal/reversal, and the limits of support.
- Test failure cases such as unavailable runtimes, missing files, bad prefixes, and process launch errors.

**Deliverable:** evidence-backed support claims and instructions another user can follow.

### 7. Package and release

- Choose packaging formats based on the supported distro scope and dependency model.
- Build reproducible release artifacts for declared Linux targets and publish checksums and release notes.
- Review dependency licenses and ensure release artifacts contain no proprietary game or runtime files.
- Set a versioning and support policy, and keep the README aligned with tested releases.

**Deliverable:** a release candidate with documented installation and rollback paths.

## Initial acceptance criteria

- A newcomer can tell from the README which title/configuration is supported and what is not.
- Microsoft sign-in uses a supported flow, does not expose passwords to Neutron, and provides a way to sign out and clear stored tokens.
- GDK downloads are offered only to a signed-in user and are obtained from the Microsoft Store through a supported path; no third-party or bundled GDK downloads are used.
- The tool can discover or accept a documented Wine/Bottles runtime and explain why an unsupported setup cannot proceed.
- Launching uses explicit arguments and does not require embedding credentials or game binaries in the project.
- Profile changes are inspectable and reversible.
- The code has automated checks for core behavior, and support claims are tied to recorded test results.

## Open decisions

1. Which Minecraft edition(s), exact versions, and launch route are the initial target?
2. Is the first deliverable a CLI, GUI, or both?
3. Which distributions and CPU architectures must the first release support?
4. What GDK-specific services or APIs are required for the selected target, and which are realistically available through Wine?
5. Should Neutron manage Bottles environments or only discover/launch existing ones?
6. What level of compatibility evidence is required before describing a title as supported?
