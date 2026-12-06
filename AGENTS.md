# Repository guidance

## Project intent

Neutron is an open-source compatibility layer intended to help Windows GDK games run on Linux through Wine and Bottles, with specialized support for the Minecraft series. The current README describes the goal but does not yet define supported games, interfaces, or implementation details. Treat those as open questions and record decisions in `PLAN.md` before implementation.

## Working agreements

- Read `README.md` and `PLAN.md` before making project changes.
- Keep changes scoped to the documented compatibility-layer goals; do not imply that every GDK game or Minecraft edition works unless verified.
- Support Microsoft account sign-in and make GDK downloads available only through the Microsoft Store while the user is signed in. Xodus is explicitly permitted as an alternative Store integration for supported games and platforms, provided its own Microsoft sign-in and license checks succeed. If neither Store nor Xodus provides a supported route for a target component, document the blocker rather than using other unofficial sources or bypassing Store access controls.
- Use Microsoft-supported authentication flows (such as browser-based OAuth where applicable). Never collect or store a user's Microsoft password; protect and minimize tokens and provide sign-out/revocation behavior.
- Prefer small, reviewable changes and document user-visible limitations and platform requirements.
- Keep Windows game binaries and proprietary runtime components out of the repository. Integrate with user-installed or properly redistributable components.
- Implement Xodus Store integration wherever its backend supports the target, but gate catalog, license, download, extraction, install, and launch operations on an active authenticated Microsoft account with the required entitlement.
- Handle game paths, user data, and process arguments safely. Avoid shell-string construction for launching processes; use argument vectors and validate paths.
- Keep Wine/Bottles-specific behavior behind explicit adapters so the compatibility logic can be tested independently.
- Add or update tests alongside implementation once the project has a defined build system. Include tests for failure paths and unsupported configurations.
- Document setup, supported configurations, troubleshooting, and known limitations in the README as functionality becomes real.

## Language direction

Use Rust for the core application and orchestration layer unless the discovery phase documents a concrete blocker. Rust is a strong default for a Linux desktop/system utility because it provides native performance, predictable deployment options, and memory safety for process and filesystem handling. Before committing to UI or packaging technologies, compare the actual requirements and maintainability tradeoffs in `PLAN.md`.

## Change boundaries

- The repository currently contains only a short README and license; do not assume there is an existing architecture or working codebase.
- Follow the staged plan in `PLAN.md`; start with requirements and feasibility validation rather than building a broad compatibility layer at once.
- Keep external integrations optional where possible and report missing Wine/Bottles installations with actionable errors.
- Do not bundle GDK downloads in Neutron. Download through the Microsoft Store only after successful sign-in, and make account, license, Store availability, and download failures clear to the user.
