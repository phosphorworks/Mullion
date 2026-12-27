<!-- SPDX-FileCopyrightText: 2026 Phosphor Works Team -->
<!-- SPDX-License-Identifier: LGPL-2.1-or-later -->

# mullion-core

Pure-IPC C++ core library for the Mullion layout and scrolling-template editor.

## Responsibility

`mullion-core` owns zone editing, undo/redo commands, snapping, auto-fill, layout templates, scrolling-template state, single-instance launch routing, and asynchronous placement IPC communication. It leaves QML presentation and window chrome to the application layer.

## Key types

| Type | What it does |
| --- | --- |
| `Mullion::EditorController` | Coordinates editing state, undo history, and placement IPC requests. |
| `Mullion::EditorIpcClient` | Connects asynchronously to the placement host socket. |
| `Mullion::IpcLayoutService` | Loads, saves, and resolves layouts over placement IPC. |
| `Mullion::EditorLaunchController` | Routes single-instance CLI invocations and activation tokens. |
| `Mullion::ZoneManager` | Stores zone lists, z-order, dividers, and geometry snapshots. |
| `Mullion::EditorGapsModel` | Exposes per-layout gap overrides and host gap defaults. |
| `Mullion::EditorTemplateModel` | Holds scrolling-template blueprint columns and width presets. |
| `Mullion::UndoController` | Wraps `QUndoStack` for QML bindings and macro operations. |

## Use

```cmake
find_package(MullionCore REQUIRED)
target_link_libraries(myapp PRIVATE MullionCore::MullionCore)
```

```cpp
#include <MullionCore/EditorController.h>

Mullion::EditorController controller;
```

## Dependencies

- Qt 6 Core and Gui
- `PhosphorIpc::PhosphorIpcCore`, `PhosphorScreens::Core`, `PhosphorIdentity`, `PhosphorLayoutApi`, `PhosphorProtocol::Types`
- `PhosphorPlacementIpc`, `PhosphorZones`, `PhosphorEngine`
