# Neutron Launcher

Neutron is an experimental Linux launcher for exploring Windows GDK game compatibility through Wine or Proton. No titles or runtime combinations are currently verified. The launcher does not download games or GDK components and does not bypass Microsoft Store access, ownership checks, or DRM. The user must supply an installed game folder.

The application is being rebuilt in C++20 with Qt 6 Widgets and CMake. Its modules separate Microsoft/Xbox authentication, instance metadata, user interface, and Wine/Proton process execution. Wine launch support and the account variables exposed to a game are experimental hooks; Neutron does not ship a GDK compatibility shim and does not claim that Xbox authentication makes a GDK game work.

## Microsoft account

Sign-in uses Microsoft's consumer OAuth device-code flow, followed by Xbox Live user authentication and XSTS authorization. Enter the displayed code on Microsoft's page. Neutron never requests or stores your Microsoft password. Xbox authentication does not establish Microsoft Store ownership or a supported Store download route on Linux.

The Entra public application ID is `cef78cde-be7e-4b86-8813-c0441d6fbcb9`. The ID is public client configuration, not a secret. The Entra app must allow consumer accounts and have the required Xbox delegated consent configured.

## Bedrock downloads with Xodus

Add Instance offers an optional Xodus download path only while a Microsoft account is signed in to Neutron. Xodus is a separate external CLI and performs its own Microsoft sign-in and Store license check; install `xodus-cli` separately and complete its sign-in when prompted. Neutron streams the Minecraft for Windows product into a new instance folder, reads `MicrosoftGame.config`, and adds the detected title to the instance grid. The current Xodus CLI does not expose a version catalog, so this requests its current package rather than a selectable historical version. Signing out of Neutron stops a running Xodus operation. The imported game launches through the configured Wine runner; GDK runtime compatibility is experimental and unverified.

Account session state is stored in `~/.config/neutron/accounts.json` with owner-only permissions on Unix systems. Sign Out removes it. Raw token-bearing network responses are never logged.

## Build

Requirements: CMake, a C++20 compiler, and Qt 6 development packages for Widgets, Network, and Xml.

```sh
cmake -S . -B build
cmake --build build
```

See [PLAN.md](PLAN.md) for feasibility limits and the staged scope.
