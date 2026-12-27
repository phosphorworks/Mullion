<!-- SPDX-FileCopyrightText: 2026 Phosphor Works Team -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

<!-- BEGIN shared: tools/sync writes this block from workspace/sync/claude-header.md. Change it there. -->
# Mullion

This file has two parts. The rules that every phosphor-works repository follows come first, from the conventions of
the workspace repository, imported below. The sections after them belong to this repository only: what it is, its
layout, how to build and test it, and its own rules, code, skills and agents, and links to the other repositories.
A section here does not repeat a convention. When a section and the conventions disagree, change one of them so
that they agree.

The Claude Code tooling comes from the plugins that `.claude/settings.json` enables and `workspace/tools/setup`
installs. The `phosphor-works` plugin has the command guard, the shared skills (`phosphor-works:build`, `debug`,
`code-audit`, `record-lesson`, `new-repo`), the shared reviewers, and the lesson index, which adds the lessons that
fit each prompt.

@../workspace/claude/conventions.md
<!-- END shared -->

## Overview

Layout editor for PlasmaZones and Phosphor. Qt 6, C++23 and QML. Application ID `org.phosphor_works.Mullion` (the `.desktop` file, the AppStream id and the
icon).

## Layout

| Folder | What it is |
| --- | --- |
| `mullion/src/` | The program: `main.cpp` sets the application up and loads the window |
| `mullion/qml/` | The `org.phosphor_works.mullion` QML module (`mullion_ui`, a static library that the program and the tests link). List every QML file in its `qt_add_qml_module` |
| `mullion/tests/` | Qt Test cases of the application, offscreen |
| `mullion/data/` | The `.desktop` file and the AppStream metadata, which install with the program |
| `libs/mullion-core/` | `MullionCore`: code that another program could use, as a library of its own (`LGPL-2.1-or-later`) |
| `flake.nix`, `nix/` | The Nix flake and package recipes (`nix/package.nix`, `nix/phosphor-libs.nix`) |

- A new library in `libs/` has the shape of `libs/mullion-core`: its own `CMakeLists.txt`, `project()`, `include/`,
  `src/`, `tests/` and find_package config. Add it in the root `CMakeLists.txt` before the application.

## Build and test

- `cmake --workflow --preset dev` configures into `build/`, builds phosphor-libs, phosphor-engine-libs,
  phosphor-components and this tree, and tests. Follow `phosphor-works:build` for the memory cap, jobs and warnings.
- CI uses the shared C++ CI of the workspace repository (`cpp-ci.yml`). It runs Arch builds (GCC and Clang),
  format checks, pin parity, and Nix builds and tests from `flake.nix`.
- `cmake/MullionDependencies.cmake` pins the phosphor-libs, phosphor-engine-libs and phosphor-components commits, the
  branding release (VERSION, URL, FILE and SHA256, changed together) and CPM.cmake. Keep the same archive hashes in
  `nix/package.nix`. `-DCPM_<library>_SOURCE=<dir>` builds against a local checkout, and the workspace superbuild
  (`cmake --workflow --preset dev` in `../workspace`) builds it with every sibling library.

## Rules

- The application, its tests and its tools are `GPL-3.0-or-later`. `libs/**` is `LGPL-2.1-or-later`, its tests
  included. The `.desktop` file and the AppStream metadata are `CC0-1.0`. `REUSE.toml` licenses the files that cannot
  hold a header, and the license texts are in `LICENSES/`.
- A user-visible change gets a line under `## Unreleased` in `CHANGELOG.md`.
