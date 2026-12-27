// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Phosphor.Design
import "EditorGeometry.js" as EditorGeometry

// Interactive zone frame on the canvas with custom color override, single/multi drag,
// snapping, fill-on-drop preview, and ResizeHandles with single-commit undo.
ZoneFrame {
    id: root

    required property var editorController
    required property var zoneData
    required property int zoneIndex
    required property int zoneCount
    required property real canvasWidth
    required property real canvasHeight
    required property bool editable
    required property real innerGap
    required property real outerGapTop
    required property real outerGapBottom
    required property real outerGapLeft
    required property real outerGapRight

    signal zoneActivated
    signal contextMenuRequested(string zoneId, point canvasPos)
    signal guidesUpdated(var guides)
    signal ghostUpdated(rect ghostRect)
    signal readoutUpdated(string text)

    readonly property string zoneId: zoneData.id ?? ""
    readonly property int zoneNumber: zoneData.zoneNumber ?? (zoneIndex + 1)
    readonly property bool isFixed: (zoneData.geometryMode ?? 0) === 1
    readonly property bool picked: editorController !== null && editorController.selectedZoneIds.indexOf(zoneId) >= 0
    readonly property bool singleSelected: picked && editorController !== null && editorController.selectionCount === 1
    readonly property bool useCustomColors: zoneData.useCustomColors === true

    readonly property color _customHighlight: zoneData.highlightColor ? zoneData.highlightColor : Theme.accent
    readonly property color _customInactive: zoneData.inactiveColor ? zoneData.inactiveColor : Theme.surface
    readonly property color _customBorder: zoneData.borderColor ? zoneData.borderColor : Theme.line
    readonly property real _customActiveOpacity: zoneData.activeOpacity !== undefined ? Number(zoneData.activeOpacity) : 0.5
    readonly property real _customInactiveOpacity: zoneData.inactiveOpacity !== undefined ? Number(zoneData.inactiveOpacity) : 0.3
    readonly property int _customBorderWidth: zoneData.borderWidth !== undefined ? Number(zoneData.borderWidth) : 2
    readonly property int _customBorderRadius: zoneData.borderRadius !== undefined ? Number(zoneData.borderRadius) : Metrics.radiusCard

    property bool _dragging: false
    property bool _resizing: false
    property real _liveX: 0
    property real _liveY: 0
    property real _liveW: 0.25
    property real _liveH: 0.25
    property real _rawLeft: 0
    property real _rawTop: 0
    property real _rawRight: 0.25
    property real _rawBottom: 0.25
    property real _dragStartX: 0
    property real _dragStartY: 0
    property real _dragStartW: 0.25
    property real _dragStartH: 0.25
    property var _fillRegion: null
    property bool _skipSnapOnCommit: false

    readonly property real _modelX: Number(zoneData.x ?? 0)
    readonly property real _modelY: Number(zoneData.y ?? 0)
    readonly property real _modelW: Number(zoneData.width ?? 0.25)
    readonly property real _modelH: Number(zoneData.height ?? 0.25)

    readonly property real _displayX: (_dragging || _resizing) ? _liveX : _modelX
    readonly property real _displayY: (_dragging || _resizing) ? _liveY : _modelY
    readonly property real _displayW: (_dragging || _resizing) ? _liveW : _modelW
    readonly property real _displayH: (_dragging || _resizing) ? _liveH : _modelH

    readonly property var _frame: EditorGeometry.zoneFrame(_displayX, _displayY, _displayW, _displayH, canvasWidth, canvasHeight, innerGap, outerGapTop, outerGapBottom, outerGapLeft, outerGapRight, 1, 1)

    objectName: "editorZone_" + zoneIndex
    x: _frame.x
    y: _frame.y
    width: _frame.width
    height: _frame.height
    z: picked ? zoneCount + 1 : zoneIndex + 1

    label: String(zoneNumber)
    text: zoneData.name ?? ""
    active: picked

    radius: useCustomColors ? Math.max(0, _customBorderRadius) : Metrics.radiusCard
    color: useCustomColors ? Theme.tint(picked ? _customHighlight : _customInactive, picked ? _customActiveOpacity : _customInactiveOpacity) : (active ? Theme.tint(Theme.accent, 0.3) : Theme.tint(Theme.surface, 0.45))
    border.width: useCustomColors ? Math.max(0, _customBorderWidth) : (active ? Metrics.focusWidth : Metrics.lineWidth)
    border.color: useCustomColors ? _customBorder : (active ? Theme.accent : Theme.tint(Theme.text, 0.28))

    function _formatPositionReadout(nx: real, ny: real): string {
        if (isFixed && editorController) {
            const ss = editorController.targetScreenSize;
            return EditorGeometry.formatPixels(nx * ss.width) + ", " + EditorGeometry.formatPixels(ny * ss.height);
        }
        return EditorGeometry.formatPercent(nx) + ", " + EditorGeometry.formatPercent(ny);
    }

    function _formatSizeReadout(nw: real, nh: real): string {
        if (isFixed && editorController) {
            const ss = editorController.targetScreenSize;
            return EditorGeometry.formatPixels(nw * ss.width) + " × " + EditorGeometry.formatPixels(nh * ss.height);
        }
        return EditorGeometry.formatPercent(nw) + " × " + EditorGeometry.formatPercent(nh);
    }

    function _commitGeometry(nx: real, ny: real, nw: real, nh: real, skipSnap: bool) {
        if (!editorController || !zoneId)
            return;
        if (isFixed) {
            const ss = editorController.targetScreenSize;
            editorController.updateZoneFixedGeometry(zoneId, nx * ss.width, ny * ss.height, nw * ss.width, nh * ss.height);
        } else {
            editorController.updateZoneGeometry(zoneId, nx, ny, nw, nh, skipSnap);
        }
    }

    function _computeSnapGuides(rawX: real, rawY: real, snappedX: real, snappedY: real, w: real, h: real): var {
        const gx = [];
        const gy = [];
        if (Math.abs(snappedX - rawX) > 0.0005) {
            gx.push(snappedX);
            if (snappedX + w < 0.999)
                gx.push(snappedX + w);
        }
        if (Math.abs(snappedY - rawY) > 0.0005) {
            gy.push(snappedY);
            if (snappedY + h < 0.999)
                gy.push(snappedY + h);
        }
        return {
            "x": gx,
            "y": gy
        };
    }

    function _cancelActiveInteraction() {
        if (!_dragging && !_resizing)
            return;
        resizeCommitFallback.stop();
        const wasDragging = _dragging;
        _dragging = false;
        _resizing = false;
        _fillRegion = null;
        guidesUpdated({
            "x": [],
            "y": []
        });
        ghostUpdated(Qt.rect(0, 0, 0, 0));
        readoutUpdated("");
        if (wasDragging && editorController && editorController.isMultiZoneDragActive())
            editorController.endMultiZoneDrag(false);
    }

    onEditableChanged: {
        if (!editable)
            _cancelActiveInteraction();
    }

    onZoneIdChanged: _cancelActiveInteraction()

    Component.onDestruction: _cancelActiveInteraction()

    function _applyResizeDelta(handleName: string, dx: real, dy: real) {
        if (!editable || canvasWidth <= 0 || canvasHeight <= 0)
            return;
        if (!_resizing) {
            root.zoneActivated();
            _rawLeft = _modelX;
            _rawTop = _modelY;
            _rawRight = _modelX + _modelW;
            _rawBottom = _modelY + _modelH;
            _liveX = _modelX;
            _liveY = _modelY;
            _liveW = _modelW;
            _liveH = _modelH;
            _resizing = true;
        }
        const relDx = dx / canvasWidth;
        const relDy = dy / canvasHeight;

        const lowHandle = handleName.toLowerCase();
        const moveLeft = lowHandle.includes("left");
        const moveRight = lowHandle.includes("right");
        const moveTop = handleName.startsWith("top");
        const moveBottom = handleName.startsWith("bottom");

        const minRel = editorController ? editorController.minZoneSize : 0.05;
        let minW = minRel;
        let minH = minRel;
        if (isFixed && editorController) {
            const ss = editorController.targetScreenSize;
            const minPx = editorController.minFixedZoneSize;
            if (ss.width > 0)
                minW = Math.min(1, minPx / ss.width);
            if (ss.height > 0)
                minH = Math.min(1, minPx / ss.height);
        }
        if (moveLeft)
            _rawLeft = EditorGeometry.clamp(_rawLeft + relDx, 0, _rawRight - minW);
        if (moveRight)
            _rawRight = EditorGeometry.clamp(_rawRight + relDx, _rawLeft + minW, 1);
        if (moveTop)
            _rawTop = EditorGeometry.clamp(_rawTop + relDy, 0, _rawBottom - minH);
        if (moveBottom)
            _rawBottom = EditorGeometry.clamp(_rawBottom + relDy, _rawTop + minH, 1);

        let finalX = _rawLeft;
        let finalY = _rawTop;
        let finalW = _rawRight - _rawLeft;
        let finalH = _rawBottom - _rawTop;

        const baseSnap = editorController !== null && (editorController.gridSnappingEnabled || editorController.edgeSnappingEnabled);
        const overrideMod = editorController ? editorController.snapOverrideModifier : 0;
        const overrideHeld = resizePointer.active && overrideMod !== 0 && (resizePointer.point.modifiers & overrideMod) !== 0;
        const snapEnabled = overrideHeld ? !baseSnap : baseSnap;
        if (snapEnabled && !isFixed) {
            const snapped = editorController.snapGeometrySelective(finalX, finalY, finalW, finalH, zoneId, moveLeft, moveRight, moveTop, moveBottom);
            if (snapped && snapped.width !== undefined && snapped.height !== undefined) {
                const gx = [];
                const gy = [];
                if (moveLeft && Math.abs(snapped.x - finalX) > 0.0005)
                    gx.push(snapped.x);
                if (moveRight && Math.abs((snapped.x + snapped.width) - (finalX + finalW)) > 0.0005)
                    gx.push(snapped.x + snapped.width);
                if (moveTop && Math.abs(snapped.y - finalY) > 0.0005)
                    gy.push(snapped.y);
                if (moveBottom && Math.abs((snapped.y + snapped.height) - (finalY + finalH)) > 0.0005)
                    gy.push(snapped.y + snapped.height);
                guidesUpdated({
                    "x": gx,
                    "y": gy
                });
                finalX = snapped.x;
                finalY = snapped.y;
                finalW = snapped.width;
                finalH = snapped.height;
            }
        } else {
            guidesUpdated({
                "x": [],
                "y": []
            });
        }

        _liveX = finalX;
        _liveY = finalY;
        _liveW = finalW;
        _liveH = finalH;
        readoutUpdated(_formatSizeReadout(_liveW, _liveH));
        resizeCommitFallback.restart();
    }

    function _commitResize() {
        if (!_resizing)
            return;
        if (!editable) {
            _cancelActiveInteraction();
            return;
        }
        resizeCommitFallback.stop();
        const nx = _liveX;
        const ny = _liveY;
        const nw = _liveW;
        const nh = _liveH;
        _resizing = false;
        guidesUpdated({
            "x": [],
            "y": []
        });
        readoutUpdated("");
        _commitGeometry(nx, ny, nw, nh, true);
    }

    Timer {
        id: resizeCommitFallback

        interval: 220
        onTriggered: {
            if (root._resizing && !resizePointer.active)
                root._commitResize();
        }
    }

    // Passive observer to detect pointer release after ResizeHandles drags (margin covers outer handle halves).
    PointHandler {
        id: resizePointer

        margin: 12
        acceptedButtons: Qt.LeftButton
        grabPermissions: PointerHandler.ApprovesTakeOverByAnything
        onActiveChanged: {
            if (!active && root._resizing)
                root._commitResize();
        }
    }

    // Left-click selection (plain, Ctrl+click toggle, Shift+click range).
    TapHandler {
        id: leftTap

        acceptedButtons: Qt.LeftButton
        gesturePolicy: TapHandler.WithinBounds
        onTapped: {
            if (!root.editorController)
                return;
            root.zoneActivated();
            const mods = leftTap.point.modifiers;
            if ((mods & Qt.ControlModifier) !== 0) {
                root.editorController.toggleSelection(root.zoneId);
            } else if ((mods & Qt.ShiftModifier) !== 0 && root.editorController.selectedZoneId !== "") {
                root.editorController.selectRange(root.editorController.selectedZoneId, root.zoneId);
            } else {
                root.editorController.selectedZoneId = root.zoneId;
            }
        }
    }

    // Right-click opens the single window-level ZoneContextMenu.
    TapHandler {
        acceptedButtons: Qt.RightButton
        gesturePolicy: TapHandler.WithinBounds
        enabled: root.editable
        onTapped: eventPoint => {
            if (!root.editorController)
                return;
            root.zoneActivated();
            if (!root.editorController.isSelected(root.zoneId))
                root.editorController.selectedZoneId = root.zoneId;
            const pos = root.mapToItem(root.parent, eventPoint.position.x, eventPoint.position.y);
            root.contextMenuRequested(root.zoneId, pos);
        }
    }

    // Drag to move (single or multi-zone) with snapping, snap-override modifier, and fill-on-drop.
    DragHandler {
        id: moveDrag

        target: null
        enabled: root.editable && root.picked
        dragThreshold: 4

        onActiveChanged: {
            if (active) {
                root.zoneActivated();
                root._dragStartX = root._modelX;
                root._dragStartY = root._modelY;
                root._dragStartW = root._modelW;
                root._dragStartH = root._modelH;
                root._liveX = root._modelX;
                root._liveY = root._modelY;
                root._liveW = root._modelW;
                root._liveH = root._modelH;
                root._fillRegion = null;
                root._skipSnapOnCommit = false;
                root._dragging = true;
                if (root.editorController && root.editorController.selectionCount > 1)
                    root.editorController.startMultiZoneDrag(root.zoneId, root._dragStartX, root._dragStartY);
            } else if (root._dragging) {
                if (!root.editable) {
                    root._cancelActiveInteraction();
                    return;
                }
                const committedFill = root._fillRegion;
                const finalX = root._liveX;
                const finalY = root._liveY;
                const finalW = root._liveW;
                const finalH = root._liveH;
                const skipSnap = root._skipSnapOnCommit;
                root._dragging = false;
                root._fillRegion = null;
                root.guidesUpdated({
                    "x": [],
                    "y": []
                });
                root.ghostUpdated(Qt.rect(0, 0, 0, 0));
                root.readoutUpdated("");

                const multiActive = root.editorController !== null && root.editorController.isMultiZoneDragActive();
                const undo = multiActive ? root.editorController.undoController : null;
                if (undo)
                    undo.beginMacro(qsTr("Move Zones"));
                if (committedFill && committedFill.width > 0 && committedFill.height > 0) {
                    root._commitGeometry(committedFill.x, committedFill.y, committedFill.width, committedFill.height, true);
                } else {
                    root._commitGeometry(finalX, finalY, finalW, finalH, skipSnap);
                }
                if (multiActive)
                    root.editorController.endMultiZoneDrag(true);
                if (undo)
                    undo.endMacro();
            }
        }

        onActiveTranslationChanged: {
            if (!active || !root._dragging || !root.editable || !root.editorController || root.canvasWidth <= 0 || root.canvasHeight <= 0)
                return;

            const rawX = EditorGeometry.clamp(root._dragStartX + activeTranslation.x / root.canvasWidth, 0, 1 - root._dragStartW);
            const rawY = EditorGeometry.clamp(root._dragStartY + activeTranslation.y / root.canvasHeight, 0, 1 - root._dragStartH);
            const mods = centroid.modifiers;

            const fillMod = root.editorController.fillOnDropModifier;
            const fillActive = root.editorController.fillOnDropEnabled && root.editorController.selectionCount === 1 && fillMod !== 0 && (mods & fillMod) !== 0;

            if (fillActive) {
                const cursorInCanvas = root.mapToItem(root.parent, centroid.position.x, centroid.position.y);
                const normX = EditorGeometry.clamp(cursorInCanvas.x / root.canvasWidth, 0, 1);
                const normY = EditorGeometry.clamp(cursorInCanvas.y / root.canvasHeight, 0, 1);
                const region = root.editorController.calculateFillRegion(root.zoneId, normX, normY);
                if (region && region.width !== undefined && region.width > 0) {
                    root._fillRegion = region;
                    root._liveX = rawX;
                    root._liveY = rawY;
                    root.guidesUpdated({
                        "x": [],
                        "y": []
                    });
                    root.ghostUpdated(Qt.rect(region.x, region.y, region.width, region.height));
                    root.readoutUpdated(root._formatSizeReadout(region.width, region.height));
                    return;
                }
            }

            root._fillRegion = null;
            root.ghostUpdated(Qt.rect(0, 0, 0, 0));

            const baseSnap = root.editorController.gridSnappingEnabled || root.editorController.edgeSnappingEnabled;
            const overrideMod = root.editorController.snapOverrideModifier;
            const overrideHeld = overrideMod !== 0 && (mods & overrideMod) !== 0;
            const snapEnabled = overrideHeld ? !baseSnap : baseSnap;
            root._skipSnapOnCommit = !snapEnabled;

            let nx = rawX;
            let ny = rawY;
            if (snapEnabled && !root.isFixed) {
                const snapped = root.editorController.snapGeometry(rawX, rawY, root._dragStartW, root._dragStartH, root.zoneId);
                if (snapped && snapped.x !== undefined && snapped.y !== undefined) {
                    nx = EditorGeometry.clamp(snapped.x, 0, 1 - root._dragStartW);
                    ny = EditorGeometry.clamp(snapped.y, 0, 1 - root._dragStartH);
                    root.guidesUpdated(root._computeSnapGuides(rawX, rawY, nx, ny, root._dragStartW, root._dragStartH));
                }
            } else {
                root.guidesUpdated({
                    "x": [],
                    "y": []
                });
            }

            root._liveX = nx;
            root._liveY = ny;
            root._liveW = root._dragStartW;
            root._liveH = root._dragStartH;
            root.readoutUpdated(root._formatPositionReadout(nx, ny));

            if (root.editorController.isMultiZoneDragActive())
                root.editorController.updateMultiZoneDrag(root.zoneId, nx, ny);
        }
    }

    Loader {
        id: resizeLoader

        anchors.fill: parent
        active: root.editable && root.singleSelected

        sourceComponent: ResizeHandles {
            onMoved: (handle, dx, dy) => root._applyResizeDelta(handle, dx, dy)
        }
    }
}
