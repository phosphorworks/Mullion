<!-- SPDX-FileCopyrightText: 2026 Phosphor Works Team -->
<!-- SPDX-License-Identifier: LGPL-2.1-or-later -->

# mullion-core

What mullion-core is for, in one paragraph.

## Responsibility

What mullion-core owns, and what it leaves to the app or to other libraries.

## Key types

| Type | What it does |
| --- | --- |
| `MullionCore::version()` | Gives the version of the library. |

## Use

```cmake
find_package(MullionCore REQUIRED)
target_link_libraries(myapp PRIVATE MullionCore::MullionCore)
```

```cpp
#include <MullionCore/Version.h>

const QString v = MullionCore::version();
```

## Dependencies

- Qt 6 Core
