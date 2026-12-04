# Repository guidance

## Project intent

Neutron is an open-source compatibility layer intended to help Windows GDK games run on Linux through Wine and Bottles, with specialized support for the Minecraft series. The current README describes the goal but does not yet define supported games, interfaces, or implementation details. Treat those as open questions and record decisions in `PLAN.md` before implementation.

## Working agreements

- Read `README.md` and `PLAN.md` before making project changes.
- Keep changes scoped to the documented compatibility-layer goals; do not imply that every GDK game or Minecraft edition works unless verified.
- Prefer small, reviewable changes and document user-visible limitations and platform requirements.
- Keep Windows game binaries and proprietary runtime components out of the repository. Integrate with user-installed or properly redistributable components.
- Do not implement DRM circumvention, license checks bypasses, or redistribution of proprietary Microsoft/Xbox components. Use documented and legally distributable interfaces.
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
