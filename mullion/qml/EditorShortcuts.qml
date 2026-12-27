// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick

// Global keyboard shortcuts for the Mullion editor window.
Item {
    id: root

    required property var editorController
    required property bool editable
    required property bool isTemplate
    required property bool confirmOpen
    required property bool menuOpen

    readonly property var undoController: editorController ? editorController.undoController : null
    readonly property bool canUndo: undoController ? undoController.canUndo : false
    readonly property bool canRedo: undoController ? undoController.canRedo : false
    readonly property bool _textInputFocused: Window.activeFocusItem !== null && (Window.activeFocusItem instanceof TextInput || Window.activeFocusItem instanceof TextEdit)
    readonly property bool zoneOpsEnabled: editable && !isTemplate && !confirmOpen && !menuOpen && !_textInputFocused && editorController !== null

    signal toggleBarRequested
    signal escapeRequested
    signal shortcutsPanelRequested

    Shortcut {
        sequence: "F11"
        enabled: !root.confirmOpen && !root.menuOpen
        onActivated: root.toggleBarRequested()
    }

    Shortcut {
        sequences: [StandardKey.HelpContents]
        enabled: !root.confirmOpen && !root.menuOpen
        onActivated: root.shortcutsPanelRequested()
    }

    Shortcut {
        sequence: "Escape"
        enabled: !root.confirmOpen && !root.menuOpen
        onActivated: root.escapeRequested()
    }

    Shortcut {
        sequences: [StandardKey.Save]
        enabled: root.editable && !root.confirmOpen && !root.menuOpen && root.editorController !== null && !root.editorController.saving && root.editorController.layoutName.trim() !== ""
        onActivated: {
            if (root.editorController)
                root.editorController.saveLayout();
        }
    }

    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: root.editable && !root.confirmOpen && !root.menuOpen && !root._textInputFocused && root.canUndo
        onActivated: {
            if (root.undoController)
                root.undoController.undo();
        }
    }

    Shortcut {
        sequences: [StandardKey.Redo]
        enabled: root.editable && !root.confirmOpen && !root.menuOpen && !root._textInputFocused && root.canRedo
        onActivated: {
            if (root.undoController)
                root.undoController.redo();
        }
    }

    Shortcut {
        sequences: [StandardKey.Delete]
        enabled: root.zoneOpsEnabled && root.editorController.selectionCount > 0
        onActivated: root.editorController.deleteSelectedZones()
    }

    Shortcut {
        sequences: [StandardKey.SelectAll]
        enabled: root.zoneOpsEnabled
        onActivated: root.editorController.selectAll()
    }

    Shortcut {
        sequences: [StandardKey.Copy]
        enabled: root.zoneOpsEnabled && root.editorController.selectionCount > 0
        onActivated: root.editorController.copyZones(root.editorController.selectedZoneIds)
    }

    Shortcut {
        sequences: [StandardKey.Cut]
        enabled: root.zoneOpsEnabled && root.editorController.selectionCount > 0
        onActivated: root.editorController.cutZones(root.editorController.selectedZoneIds)
    }

    Shortcut {
        sequences: [StandardKey.Paste]
        enabled: root.zoneOpsEnabled && root.editorController.canPaste
        onActivated: root.editorController.pasteZones(false)
    }

    Shortcut {
        sequences: ["Ctrl+Shift+V"]
        enabled: root.zoneOpsEnabled && root.editorController.canPaste
        onActivated: root.editorController.pasteZones(true)
    }

    Shortcut {
        id: duplicateShortcut

        sequence: root.editorController ? root.editorController.editorDuplicateShortcut : ""
        enabled: root.zoneOpsEnabled && root.editorController.selectionCount > 0
        onActivated: root.editorController.duplicateSelectedZones()
    }

    Shortcut {
        id: splitHorizontalShortcut

        sequence: root.editorController ? root.editorController.editorSplitHorizontalShortcut : ""
        enabled: root.zoneOpsEnabled && root.editorController.selectedZoneId !== ""
        onActivated: root.editorController.splitZone(root.editorController.selectedZoneId, true)
    }

    Shortcut {
        id: splitVerticalShortcut

        sequence: root.editorController ? root.editorController.editorSplitVerticalShortcut : ""
        enabled: root.zoneOpsEnabled && root.editorController.selectedZoneId !== ""
        onActivated: root.editorController.splitZone(root.editorController.selectedZoneId, false)
    }

    Shortcut {
        id: fillShortcut

        sequence: root.editorController ? root.editorController.editorFillShortcut : ""
        enabled: root.zoneOpsEnabled && root.editorController.selectedZoneId !== ""
        onActivated: root.editorController.expandToFillSpace(root.editorController.selectedZoneId)
    }
}
