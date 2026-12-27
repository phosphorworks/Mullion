<!-- SPDX-FileCopyrightText: 2026 Phosphor Works Team -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Mullion

Layout editor for PlasmaZones and Phosphor.

## Features

- Create and edit zone layouts for PlasmaZones and Phosphor.

## Install

Build and install Mullion from source:

```sh
cmake --workflow --preset release
cmake --install build-release
```

## Build

```sh
cmake --workflow --preset dev
```

This command configures into `build/`, builds and runs the tests. It needs CMake 3.25, Ninja, Qt 6.11 and the KDE
Extra CMake Modules. The first configure downloads the pinned phosphor-libs, phosphor-engine-libs, phosphor-components
and branding archives.

## Contributing

[CONTRIBUTING.md](CONTRIBUTING.md) tells how to propose a change, which licenses apply, and how to sign off your
commits.

## License

GPL-3.0-or-later. The license texts are in `LICENSES/`.
