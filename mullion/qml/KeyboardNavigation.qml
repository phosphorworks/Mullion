// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick

// Keyboard navigation handler for zone selection cycling and arrow move/resize.
Item {
    id: root

    required property var editorController
    required property bool editable

    function handleKeyPress(event): bool {
        if (!editorController) {
            event.accepted = false;
            return false;
        }

        const isModifierOnly = (event.key === Qt.Key_Shift && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) || event.key === Qt.Key_Control || event.key === Qt.Key_Alt || event.key === Qt.Key_Meta;
        if (isModifierOnly) {
            event.accepted = false;
            return false;
        }

        const tabKey = event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab;
        const ctrl = (event.modifiers & Qt.ControlModifier) !== 0;
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0;

        if (tabKey && ctrl) {
            event.accepted = true;
            const currentId = editorController.selectedZoneId || "";
            if (shift || event.key === Qt.Key_Backtab) {
                if (currentId === "") {
                    const zones = editorController.zones;
                    if (zones && zones.length > 0 && zones[zones.length - 1].id) {
                        editorController.selectedZoneId = zones[zones.length - 1].id;
                        return true;
                    }
                }
                editorController.selectPreviousZone();
                return true;
            }
            if (currentId === "") {
                const zones = editorController.zones;
                if (zones && zones.length > 0 && zones[0].id) {
                    editorController.selectedZoneId = zones[0].id;
                    return true;
                }
            }
            editorController.selectNextZone();
            return true;
        }

        if (!editable) {
            event.accepted = false;
            return false;
        }

        const selectedId = editorController.selectedZoneId || "";
        if (selectedId !== "") {
            const step = 0.01;
            let direction = -1;
            if (event.key === Qt.Key_Left)
                direction = 0;
            else if (event.key === Qt.Key_Right)
                direction = 1;
            else if (event.key === Qt.Key_Up)
                direction = 2;
            else if (event.key === Qt.Key_Down)
                direction = 3;

            if (direction >= 0) {
                event.accepted = true;
                if (shift)
                    editorController.resizeSelectedZones(direction, step);
                else
                    editorController.moveSelectedZones(direction, step);
                return true;
            }
        }

        event.accepted = false;
        return false;
    }
}
