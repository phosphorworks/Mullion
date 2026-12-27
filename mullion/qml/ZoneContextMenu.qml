// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Phosphor.Design
import "EditorGeometry.js" as EditorGeometry

// Single window-level zone context menu backed by Phosphor.Design ContextMenu.
// Defers every model mutation with Qt.callLater so closing the menu never tears down
// a Repeater delegate synchronously inside the click handler.
ContextMenu {
    id: root

    required property var editorController
    property string targetZoneId: ""

    anchors.fill: parent
    boundsMargin: Metrics.space8
    minWidth: 248
    maxWidth: 320
    accessibleName: qsTr("Zone menu")

    function openForZone(zoneId: string, anchorXPos: real, anchorYPos: real) {
        if (!editorController || !zoneId)
            return;
        targetZoneId = zoneId;
        const canPasteNow = editorController.canPaste;
        const splitH = EditorGeometry.shortcutKeys(editorController.editorSplitHorizontalShortcut || "Ctrl+Shift+H");
        const splitV = EditorGeometry.shortcutKeys(editorController.editorSplitVerticalShortcut || "Ctrl+Alt+V");
        const fillKey = EditorGeometry.shortcutKeys(editorController.editorFillShortcut || "Ctrl+Shift+F");
        const dupKey = EditorGeometry.shortcutKeys(editorController.editorDuplicateShortcut || "Ctrl+D");

        const menuItems = [
            {
                "id": "splitHorizontal",
                "label": qsTr("Split into rows"),
                "shortcut": splitH
            },
            {
                "id": "splitVertical",
                "label": qsTr("Split into columns"),
                "shortcut": splitV
            },
            {
                "id": "fill",
                "label": qsTr("Fill free space"),
                "shortcut": fillKey
            },
            {
                "separator": true
            },
            {
                "id": "copy",
                "label": qsTr("Copy"),
                "shortcut": EditorGeometry.shortcutKeys("Ctrl+C")
            },
            {
                "id": "cut",
                "label": qsTr("Cut"),
                "shortcut": EditorGeometry.shortcutKeys("Ctrl+X")
            },
            {
                "id": "paste",
                "label": qsTr("Paste"),
                "shortcut": EditorGeometry.shortcutKeys("Ctrl+V"),
                "enabled": canPasteNow
            },
            {
                "id": "duplicate",
                "label": qsTr("Duplicate"),
                "shortcut": dupKey
            },
            {
                "separator": true
            },
            {
                "id": "front",
                "label": qsTr("To the front")
            },
            {
                "id": "forward",
                "label": qsTr("Forward")
            },
            {
                "id": "backward",
                "label": qsTr("Backward")
            },
            {
                "id": "back",
                "label": qsTr("To the back")
            },
            {
                "separator": true
            },
            {
                "id": "delete",
                "label": qsTr("Delete"),
                "shortcut": EditorGeometry.shortcutKeys("Del"),
                "danger": true
            },
            {
                "id": "deleteFill",
                "label": qsTr("Delete and fill"),
                "danger": true
            }
        ];

        open(anchorXPos, anchorYPos, menuItems);
    }

    onTriggered: (id, item) => {
        const ctrl = root.editorController;
        const zoneId = root.targetZoneId;
        if (!ctrl || !zoneId)
            return;

        Qt.callLater(() => {
            if (!ctrl)
                return;
            const ids = ctrl.selectionCount > 1 && ctrl.isSelected(zoneId) ? ctrl.selectedZoneIds : [zoneId];

            if (id === "splitHorizontal") {
                ctrl.splitZone(zoneId, true);
            } else if (id === "splitVertical") {
                ctrl.splitZone(zoneId, false);
            } else if (id === "fill") {
                ctrl.expandToFillSpace(zoneId);
            } else if (id === "copy") {
                ctrl.copyZones(ids);
            } else if (id === "cut") {
                ctrl.cutZones(ids);
            } else if (id === "paste") {
                ctrl.pasteZones(false);
            } else if (id === "duplicate") {
                if (ids.length > 1)
                    ctrl.duplicateSelectedZones();
                else
                    ctrl.duplicateZone(zoneId);
            } else if (id === "front") {
                ctrl.bringToFront(zoneId);
            } else if (id === "forward") {
                ctrl.bringForward(zoneId);
            } else if (id === "backward") {
                ctrl.sendBackward(zoneId);
            } else if (id === "back") {
                ctrl.sendToBack(zoneId);
            } else if (id === "delete") {
                if (ids.length > 1)
                    ctrl.deleteSelectedZones();
                else
                    ctrl.deleteZone(zoneId);
            } else if (id === "deleteFill") {
                ctrl.deleteZoneWithFill(zoneId, true);
            }
        });
    }
}
