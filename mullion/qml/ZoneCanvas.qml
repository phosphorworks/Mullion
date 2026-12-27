// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Phosphor.Design
import "EditorGeometry.js" as EditorGeometry

// Interactive zone canvas: grid lines, empty state, zones, shared-edge dividers,
// rubber-band selection, fill-on-drop ghost, snap guides, and move/resize readout pill.
Item {
    id: root

    required property var editorController
    required property bool editable

    signal canvasInteracted
    signal contextMenuRequested(string zoneId, point canvasPos)

    readonly property var _zones: (editorController && editorController.zonesVersion >= 0) ? editorController.zones : []
    readonly property var _gaps: editorController ? editorController.gaps : null
    readonly property real _innerGap: _gaps ? (_gaps.hasZonePaddingOverride ? _gaps.zonePadding : _gaps.globalZonePadding) : Metrics.space8
    readonly property real _baseOuterGap: _gaps ? (_gaps.hasOuterGapOverride ? _gaps.outerGap : _gaps.globalOuterGap) : Metrics.space8
    readonly property bool _hasPerSideOverride: _gaps !== null && _gaps.usePerSideOuterGap && (_gaps.outerGapTop >= 0 || _gaps.outerGapBottom >= 0 || _gaps.outerGapLeft >= 0 || _gaps.outerGapRight >= 0)
    readonly property bool _perSideOuter: _gaps !== null && (_hasPerSideOverride || (!_gaps.hasOuterGapOverride && _gaps.globalUsePerSideOuterGap))
    readonly property real _outerTop: _perSideOuter && _gaps ? (_hasPerSideOverride && _gaps.outerGapTop >= 0 ? _gaps.outerGapTop : (_gaps.globalUsePerSideOuterGap ? _gaps.globalOuterGapTop : _gaps.globalOuterGap)) : _baseOuterGap
    readonly property real _outerBottom: _perSideOuter && _gaps ? (_hasPerSideOverride && _gaps.outerGapBottom >= 0 ? _gaps.outerGapBottom : (_gaps.globalUsePerSideOuterGap ? _gaps.globalOuterGapBottom : _gaps.globalOuterGap)) : _baseOuterGap
    readonly property real _outerLeft: _perSideOuter && _gaps ? (_hasPerSideOverride && _gaps.outerGapLeft >= 0 ? _gaps.outerGapLeft : (_gaps.globalUsePerSideOuterGap ? _gaps.globalOuterGapLeft : _gaps.globalOuterGap)) : _baseOuterGap
    readonly property real _outerRight: _perSideOuter && _gaps ? (_hasPerSideOverride && _gaps.outerGapRight >= 0 ? _gaps.outerGapRight : (_gaps.globalUsePerSideOuterGap ? _gaps.globalOuterGapRight : _gaps.globalOuterGap)) : _baseOuterGap

    readonly property bool _showGrid: editorController !== null && editorController.gridOverlayVisible && editorController.gridSnappingEnabled
    readonly property int _gridCols: {
        const step = editorController ? editorController.snapIntervalX : 0.1;
        return step > 0.005 ? Math.max(0, Math.floor(1 / step) - 1) : 0;
    }
    readonly property int _gridRows: {
        const step = editorController ? editorController.snapIntervalY : 0.1;
        return step > 0.005 ? Math.max(0, Math.floor(1 / step) - 1) : 0;
    }

    property var guides: ({
            "x": [],
            "y": []
        })
    property rect ghost: Qt.rect(0, 0, 0, 0)
    property rect band: Qt.rect(0, 0, 0, 0)
    property string readout: ""

    // Bounding box of selected zones in canvas coordinates (used by ZoneTools & ZoneInspector).
    readonly property rect selectionBox: {
        const selected = (editorController && editorController.zonesVersion >= 0) ? editorController.selectedZoneIds : [];
        if (!selected || selected.length === 0 || width <= 0 || height <= 0)
            return Qt.rect(0, 0, 0, 0);
        let left = width;
        let top = height;
        let right = 0;
        let bottom = 0;
        let found = false;
        for (let i = 0; i < _zones.length; ++i) {
            const z = _zones[i];
            if (!z || !selected.includes(z.id))
                continue;
            const f = EditorGeometry.zoneFrame(z.x, z.y, z.width, z.height, width, height, _innerGap, _outerTop, _outerBottom, _outerLeft, _outerRight, 1, 1);
            left = Math.min(left, f.x);
            top = Math.min(top, f.y);
            right = Math.max(right, f.x + f.width);
            bottom = Math.max(bottom, f.y + f.height);
            found = true;
        }
        return found ? Qt.rect(left, top, right - left, bottom - top) : Qt.rect(0, 0, 0, 0);
    }

    // Background canvas mouse area: click to clear selection, double-click to add a zone,
    // drag to rubber-band select zones.
    MouseArea {
        id: canvasMouse

        property point pressOrigin: Qt.point(0, 0)
        property bool bandActive: false

        anchors.fill: parent
        acceptedButtons: Qt.LeftButton

        onPressed: mouse => {
            pressOrigin = Qt.point(mouse.x, mouse.y);
            bandActive = false;
            root.canvasInteracted();
        }

        onPositionChanged: mouse => {
            if (!pressed || !root.editable)
                return;
            const dx = mouse.x - pressOrigin.x;
            const dy = mouse.y - pressOrigin.y;
            if (!bandActive && (Math.abs(dx) > 5 || Math.abs(dy) > 5))
                bandActive = true;
            if (bandActive) {
                const bx = Math.min(pressOrigin.x, mouse.x);
                const by = Math.min(pressOrigin.y, mouse.y);
                const bw = Math.abs(dx);
                const bh = Math.abs(dy);
                root.band = Qt.rect(bx, by, bw, bh);
            }
        }

        onReleased: mouse => {
            if (bandActive && root.editorController && root.width > 0 && root.height > 0) {
                const additive = (mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) !== 0;
                root.editorController.selectZonesInRect(root.band.x / root.width, root.band.y / root.height, root.band.width / root.width, root.band.height / root.height, additive);
            } else if (!bandActive && root.editorController) {
                root.editorController.clearSelection();
            }
            bandActive = false;
            root.band = Qt.rect(0, 0, 0, 0);
        }

        onCanceled: {
            bandActive = false;
            root.band = Qt.rect(0, 0, 0, 0);
        }

        onDoubleClicked: mouse => {
            if (!root.editable || !root.editorController || root.width <= 0 || root.height <= 0)
                return;
            const w = 0.25;
            const h = 0.25;
            const nx = EditorGeometry.clamp(mouse.x / root.width - w / 2, 0, 1 - w);
            const ny = EditorGeometry.clamp(mouse.y / root.height - h / 2, 0, 1 - h);
            root.editorController.addZone(nx, ny, w, h);
        }
    }

    // Grid lines when snapping grid overlay is visible.
    Repeater {
        model: root._showGrid ? root._gridCols : 0

        Rectangle {
            required property int index

            readonly property real stepX: root.editorController ? root.editorController.snapIntervalX : 0.1

            x: Math.round((index + 1) * stepX * root.width)
            width: Metrics.lineWidth
            height: root.height
            color: Theme.line
        }
    }

    Repeater {
        model: root._showGrid ? root._gridRows : 0

        Rectangle {
            required property int index

            readonly property real stepY: root.editorController ? root.editorController.snapIntervalY : 0.1

            y: Math.round((index + 1) * stepY * root.height)
            width: root.width
            height: Metrics.lineWidth
            color: Theme.line
        }
    }

    // Empty state matching 08-Editor 01-Layout.qml ("No zones" / "Add a zone").
    Loader {
        id: emptyStateLoader

        objectName: "zoneEmptyStateLoader"
        anchors.centerIn: parent
        width: 320
        height: 180
        active: root._zones.length === 0

        sourceComponent: EmptyState {
            objectName: "zoneEmptyState"
            iconName: "zones"
            text: qsTr("No zones")

            Button {
                objectName: "emptyAddZoneButton"
                visible: root.editable
                text: qsTr("Add a zone")
                icon.name: "plus"
                onClicked: {
                    if (root.editorController)
                        root.editorController.addZone(0.375, 0.375, 0.25, 0.25);
                }
            }
        }
    }

    // Zone delegates in their own z-layer so many zones never stack above dividers, ghosts, guides, or readouts.
    // Model is zone count so geometry edits do not recreate delegates mid-drag.
    Item {
        id: zoneLayer

        anchors.fill: parent
        z: 1

        Repeater {
            id: zoneRepeater

            model: root._zones.length

            EditorZoneItem {
                required property int index

                editorController: root.editorController
                zoneData: root._zones[index] ?? ({})
                zoneIndex: index
                zoneCount: root._zones.length
                canvasWidth: root.width
                canvasHeight: root.height
                editable: root.editable
                innerGap: root._innerGap
                outerGapTop: root._outerTop
                outerGapBottom: root._outerBottom
                outerGapLeft: root._outerLeft
                outerGapRight: root._outerRight

                onZoneActivated: root.canvasInteracted()
                onContextMenuRequested: (zoneId, canvasPos) => root.contextMenuRequested(zoneId, canvasPos)
                onGuidesUpdated: g => root.guides = g
                onGhostUpdated: rect => root.ghost = rect
                onReadoutUpdated: text => root.readout = text
            }
        }
    }

    // Shared-edge divider handles.
    DividerLayer {
        id: dividerLayer

        z: 20
        editorController: root.editorController
        editable: root.editable
        canvasWidth: root.width
        canvasHeight: root.height
        onReadoutChanged: text => root.readout = text
    }

    // Fill-on-drop ghost preview rectangle.
    Rectangle {
        readonly property var place: EditorGeometry.zoneFrame(root.ghost.x, root.ghost.y, root.ghost.width, root.ghost.height, root.width, root.height, root._innerGap, root._outerTop, root._outerBottom, root._outerLeft, root._outerRight, 1, 1)

        objectName: "fillGhostRect"
        z: 25
        visible: root.ghost.width > 0 && root.ghost.height > 0
        x: place.x
        y: place.y
        width: place.width
        height: place.height
        radius: Metrics.radiusCard
        color: Theme.tint(Theme.accent, 0.12)
        border.width: Metrics.focusWidth
        border.color: Theme.tint(Theme.accent, 0.6)
    }

    // Rubber-band selection rectangle.
    Rectangle {
        objectName: "rubberBandRect"
        z: 26
        visible: root.band.width > 0 && root.band.height > 0
        x: root.band.x
        y: root.band.y
        width: root.band.width
        height: root.band.height
        radius: Metrics.radiusInner
        color: Theme.tint(Theme.accent, 0.12)
        border.width: Metrics.lineWidth
        border.color: Theme.accent
    }

    // Snap guide lines.
    Repeater {
        model: root.guides.x ?? []

        Rectangle {
            required property real modelData

            z: 28
            x: Math.round(modelData * root.width)
            width: Metrics.lineWidth
            height: root.height
            color: Theme.target
        }
    }

    Repeater {
        model: root.guides.y ?? []

        Rectangle {
            required property real modelData

            z: 28
            y: Math.round(modelData * root.height)
            width: root.width
            height: Metrics.lineWidth
            color: Theme.target
        }
    }

    // Live move/resize readout pill.
    Rectangle {
        objectName: "readoutPill"
        z: 30
        visible: root.readout !== ""
        x: {
            const box = root.selectionBox;
            const rawX = box.width > 0 ? box.x + (box.width - width) / 2 : (root.width - width) / 2;
            return Math.round(EditorGeometry.clamp(rawX, Metrics.space8, Math.max(Metrics.space8, root.width - width - Metrics.space8)));
        }
        y: {
            const box = root.selectionBox;
            const rawY = box.height > 0 ? box.y + box.height / 2 + 44 : root.height / 2 + 44;
            return Math.round(EditorGeometry.clamp(rawY, Metrics.space8, Math.max(Metrics.space8, root.height - height - Metrics.space8)));
        }
        width: readoutText.implicitWidth + 2 * Metrics.space10
        height: Metrics.controlHeight - Metrics.space4
        radius: height / 2
        color: Theme.surface
        border.width: Metrics.lineWidth
        border.color: Theme.line

        Text {
            id: readoutText

            anchors.centerIn: parent
            text: root.readout
            textFormat: Text.PlainText
            color: Theme.text
            font.family: Metrics.fontMono
            font.pixelSize: Metrics.textLabel
            font.weight: Metrics.weightBody
        }
    }
}
