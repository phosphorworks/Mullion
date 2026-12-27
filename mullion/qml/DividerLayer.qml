// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Phosphor.Design
import "EditorGeometry.js" as EditorGeometry

// Renders shared-edge SplitHandle dividers when no zone is selected.
Item {
    id: root

    required property var editorController
    required property bool editable
    required property real canvasWidth
    required property real canvasHeight

    signal readoutChanged(string text)

    readonly property var _zones: (editorController && editorController.zonesVersion >= 0) ? editorController.zones : []
    readonly property real _minZoneSize: editorController ? editorController.minZoneSize : 0.05
    readonly property var _dividers: EditorGeometry.computeDividers(_zones, _minZoneSize)

    anchors.fill: parent

    Repeater {
        id: dividerRepeater

        model: root.editable && root.editorController && root.editorController.selectionCount === 0 ? root._dividers.length : 0

        SplitHandle {
            id: handle

            required property int index
            readonly property var edge: root._dividers[index] ?? ({
                    "upright": true,
                    "at": 0,
                    "from": 0,
                    "to": 0,
                    "minAt": root._minZoneSize,
                    "maxAt": 1 - root._minZoneSize,
                    "zoneId1": "",
                    "zoneId2": ""
                })

            property bool _dragging: false
            property bool _dragCancelled: false
            property string _dragZoneId1: ""
            property string _dragZoneId2: ""
            property bool _dragUpright: true
            property real _liveAt: 0

            readonly property real _effectiveAt: _dragging ? _liveAt : edge.at

            objectName: "dividerHandle_" + index
            x: edge.upright ? Math.round(_effectiveAt * root.canvasWidth - width / 2) : Math.round((edge.from + edge.to) / 2 * root.canvasWidth - width / 2)
            y: edge.upright ? Math.round((edge.from + edge.to) / 2 * root.canvasHeight - height / 2) : Math.round(_effectiveAt * root.canvasHeight - height / 2)
            orientation: edge.upright ? Qt.Vertical : Qt.Horizontal
            label: edge.upright ? qsTr("Edge between two columns of zones") : qsTr("Edge between two rows of zones")

            onEdgeChanged: {
                if (_dragging && (edge.zoneId1 !== _dragZoneId1 || edge.zoneId2 !== _dragZoneId2 || edge.upright !== _dragUpright)) {
                    _dragging = false;
                    _dragCancelled = true;
                    root.readoutChanged("");
                }
            }

            Component.onDestruction: {
                if (_dragging) {
                    _dragging = false;
                    root.readoutChanged("");
                }
            }

            onPressedChanged: {
                if (pressed) {
                    if (!root.editable)
                        return;
                    _dragZoneId1 = edge.zoneId1;
                    _dragZoneId2 = edge.zoneId2;
                    _dragUpright = edge.upright;
                    _dragCancelled = false;
                    _liveAt = edge.at;
                    _dragging = true;
                } else {
                    const wasDragging = _dragging;
                    _dragging = false;
                    _dragCancelled = false;
                    if (wasDragging) {
                        root.readoutChanged("");
                        if (root.editable && root.editorController && _dragZoneId1 && _dragZoneId2) {
                            const targetX = _dragUpright ? _liveAt : 0;
                            const targetY = _dragUpright ? 0 : _liveAt;
                            root.editorController.resizeZonesAtDivider(_dragZoneId1, _dragZoneId2, targetX, targetY, _dragUpright);
                        }
                    }
                }
            }

            onMoved: delta => {
                const span = edge.upright ? root.canvasWidth : root.canvasHeight;
                if (!root.editable || _dragCancelled || span <= 0)
                    return;
                if (!_dragging) {
                    _dragZoneId1 = edge.zoneId1;
                    _dragZoneId2 = edge.zoneId2;
                    _dragUpright = edge.upright;
                    _liveAt = edge.at;
                    _dragging = true;
                }
                const lo = edge.minAt !== undefined ? edge.minAt : root._minZoneSize;
                const hi = edge.maxAt !== undefined ? edge.maxAt : 1 - root._minZoneSize;
                _liveAt = EditorGeometry.clamp(_liveAt + delta / span, lo, hi);
                root.readoutChanged(EditorGeometry.formatPercent(_liveAt));
            }

            onNudged: direction => {
                if (!root.editable || !root.editorController || !edge.zoneId1 || !edge.zoneId2)
                    return;
                const lo = edge.minAt !== undefined ? edge.minAt : root._minZoneSize;
                const hi = edge.maxAt !== undefined ? edge.maxAt : 1 - root._minZoneSize;
                const nextAt = EditorGeometry.clamp(edge.at + direction * 0.01, lo, hi);
                const targetX = edge.upright ? nextAt : 0;
                const targetY = edge.upright ? 0 : nextAt;
                root.editorController.resizeZonesAtDivider(edge.zoneId1, edge.zoneId2, targetX, targetY, edge.upright);
            }
        }
    }
}
