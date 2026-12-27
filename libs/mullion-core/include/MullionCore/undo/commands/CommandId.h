// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

namespace Mullion {

/// Command type IDs for QUndoCommand::mergeWith().
enum CommandId {
    UpdateGeometry = 1,
    UpdateAppearance = 2,
    ChangeZOrder = 3,
    UpdateLayoutName = 4,
    ChangeSelection = 5,
    UpdateGapOverride = 8,
    UpdateFixedGeometry = 9,
    UpdateTemplate = 10
};

} // namespace Mullion
