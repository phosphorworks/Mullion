// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Phosphor.Design
import "EditorGeometry.js" as EditorGeometry

// Scrolling-strip template canvas matching 08-Editor StripCanvas.qml & 04-Template.qml.
// Supports horizontal and vertical strips, Flickable overflow, SplitHandle width drag,
// ZoneTools column actions, and keyboard navigation.
Item {
    id: root

    required property var editorController
    required property bool editable

    signal canvasInteracted

    readonly property var templateModel: editorController ? editorController.scrollingTemplate : null
    readonly property var columns: templateModel ? templateModel.columns : []
    readonly property int columnCount: columns ? columns.length : 0
    readonly property bool vertical: editorController ? editorController.templatePreviewVertical : false
    readonly property var _consts: templateModel ? templateModel.scrollingConstants() : ({})
    readonly property real _propMin: _consts.proportionMin !== undefined ? Number(_consts.proportionMin) : 0.05
    readonly property real _propMax: _consts.proportionMax !== undefined ? Number(_consts.proportionMax) : 1.0
    readonly property real _keyResizeStep: _consts.keyboardResizeStep !== undefined ? Number(_consts.keyboardResizeStep) : 0.01

    property int selected: -1
    property bool _handleDragging: false

    onEditableChanged: {
        if (!editable)
            _handleDragging = false;
    }

    readonly property real gap: Metrics.space8
    readonly property real _frameWidth: vertical ? Math.round(_frameHeight * 16 / 9) : Math.round(width * 0.62)
    readonly property real _frameHeight: vertical ? Math.round(height * 0.5) : Math.round(_frameWidth * 9 / 16)
    readonly property rect frame: vertical ? Qt.rect(Math.round((width - _frameWidth) / 2), 96, _frameWidth, _frameHeight) : Qt.rect(Metrics.space20, Math.round((height - _frameHeight) / 2) + 24, _frameWidth, _frameHeight)
    readonly property real _along: vertical ? frame.height : frame.width

    readonly property var _starts: {
        const starts = [];
        let at = 0;
        for (let i = 0; i < columnCount; ++i) {
            starts.push(at);
            at += Number(columns[i].width ?? 0.5);
        }
        return starts;
    }

    readonly property real _totalSpan: {
        let sum = 0;
        for (let i = 0; i < columnCount; ++i)
            sum += Number(columns[i].width ?? 0.5);
        return Math.max(1, sum);
    }

    onColumnCountChanged: {
        if (selected >= columnCount)
            selected = columnCount - 1;
    }

    onVerticalChanged: {
        stripFlick.contentX = 0;
        stripFlick.contentY = 0;
    }

    Connections {
        target: root.editorController
        enabled: root.editorController !== null

        function onLayoutIdChanged() {
            root.selected = -1;
            stripFlick.contentX = 0;
            stripFlick.contentY = 0;
        }
    }

    function _revealColumn(index: int) {
        if (index < 0 || index >= columnCount || _along <= 0)
            return;
        const low = _starts[index] * _along;
        const high = low + Number(columns[index].width ?? 0.5) * _along;
        if (vertical) {
            const viewH = stripFlick.height;
            const maxY = Math.max(0, stripFlick.contentHeight - viewH);
            if (low < stripFlick.contentY)
                stripFlick.contentY = Math.max(0, low);
            else if (high > stripFlick.contentY + viewH)
                stripFlick.contentY = Math.max(0, Math.min(high - viewH, maxY));
        } else {
            const viewW = stripFlick.width;
            const maxX = Math.max(0, stripFlick.contentWidth - viewW);
            if (low < stripFlick.contentX)
                stripFlick.contentX = Math.max(0, low);
            else if (high > stripFlick.contentX + viewW)
                stripFlick.contentX = Math.max(0, Math.min(high - viewW, maxX));
        }
    }

    function handleKeyPress(event): bool {
        if (!templateModel)
            return false;
        const lowKey = vertical ? Qt.Key_Up : Qt.Key_Left;
        const highKey = vertical ? Qt.Key_Down : Qt.Key_Right;
        if (event.key === lowKey || event.key === highKey) {
            const dir = event.key === highKey ? 1 : -1;
            if ((event.modifiers & Qt.ShiftModifier) !== 0) {
                if (root.editable && selected >= 0 && selected < columnCount) {
                    event.accepted = true;
                    if (!event.isAutoRepeat)
                        templateModel.beginWidthDrag();
                    const cur = Number(columns[selected].width ?? 0.5);
                    templateModel.setColumnWidth(selected, EditorGeometry.clamp(cur + dir * root._keyResizeStep, root._propMin, root._propMax), true);
                    _revealColumn(selected);
                    return true;
                }
            } else if ((event.modifiers & Qt.ControlModifier) !== 0) {
                if (root.editable && selected >= 0 && selected < columnCount) {
                    const target = selected + dir;
                    if (target >= 0 && target < columnCount) {
                        event.accepted = true;
                        templateModel.moveColumn(selected, target);
                        selected = target;
                        _revealColumn(target);
                        return true;
                    }
                }
            } else if (columnCount > 0) {
                event.accepted = true;
                selected = Math.max(0, Math.min(columnCount - 1, selected < 0 ? 0 : selected + dir));
                _revealColumn(selected);
                return true;
            }
            return false;
        }
        if (event.key === Qt.Key_Delete && root.editable && selected >= 0 && selected < columnCount) {
            event.accepted = true;
            templateModel.removeColumn(selected);
            return true;
        }
        return false;
    }

    function _act(index: int, id: string) {
        if (!root.editable || !templateModel || index < 0 || index >= columnCount)
            return;
        if (id === "start" && index > 0) {
            const from = index;
            templateModel.moveColumn(from, from - 1);
            selected = from - 1;
        } else if (id === "end" && index < columnCount - 1) {
            const from = index;
            templateModel.moveColumn(from, from + 1);
            selected = from + 1;
        } else if (id === "mode") {
            const isTabbed = Number(columns[index].display ?? 0) === 1;
            templateModel.setColumnDisplay(index, isTabbed ? 0 : 1);
        } else if (id === "remove") {
            templateModel.removeColumn(index);
            if (selected >= columnCount)
                selected = columnCount - 1;
        }
    }

    objectName: "stripCanvas"

    TapHandler {
        onTapped: {
            root.selected = -1;
            root.canvasInteracted();
        }
    }

    // Screen viewport frame.
    Rectangle {
        objectName: "stripViewportFrame"
        x: root.frame.x
        y: root.frame.y
        width: root.frame.width
        height: root.frame.height
        radius: Metrics.radiusControl
        color: Theme.tint(Theme.surface, 0.35)
        border.width: Metrics.lineWidth
        border.color: Theme.tint(Theme.text, 0.4)
    }

    Icon {
        x: root.frame.x + Metrics.space4
        y: root.frame.y - height - Metrics.space6
        name: "screen"
        size: Metrics.iconSmall
        color: Theme.muted
    }

    // Empty state matching 08-Editor 04-Template.qml.
    Loader {
        objectName: "stripEmptyStateLoader"
        x: root.frame.x
        y: root.frame.y
        width: root.frame.width
        height: root.frame.height
        active: root.columnCount === 0

        sourceComponent: EmptyState {
            objectName: "stripEmptyState"
            iconName: "scrolling"
            text: qsTr("No columns")

            Button {
                objectName: "emptyAddColumnButton"
                visible: root.editable
                text: qsTr("Add a column")
                icon.name: "plus"
                onClicked: {
                    if (root.editable && root.templateModel) {
                        root.templateModel.addColumn();
                        root.selected = 0;
                    }
                }
            }
        }
    }

    // Scrollable strip anchored at the screen viewport origin so columns past 100%
    // continue past the viewport frame just like 04-Template.qml, and can be scrolled.
    Flickable {
        id: stripFlick

        objectName: "stripFlickable"
        x: root.frame.x
        y: root.frame.y
        width: root.vertical ? root.frame.width : Math.max(root.frame.width, root.width - root.frame.x)
        height: root.vertical ? Math.max(root.frame.height, root.height - root.frame.y) : root.frame.height
        visible: root.columnCount > 0
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: root.vertical ? width : Math.max(width, Math.round(root._totalSpan * root.frame.width) + Metrics.space20)
        contentHeight: root.vertical ? Math.max(height, Math.round(root._totalSpan * root.frame.height) + Metrics.space20) : height
        interactive: !root._handleDragging && (root.vertical ? contentHeight > height : contentWidth > width)

        ScrollBar.horizontal: ScrollBar {
            policy: root.vertical ? ScrollBar.AlwaysOff : ScrollBar.AsNeeded
        }
        ScrollBar.vertical: ScrollBar {
            policy: root.vertical ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        }

        Item {
            id: stripContent

            width: stripFlick.contentWidth
            height: stripFlick.contentHeight

            Repeater {
                id: columnRepeater

                model: root.columnCount

                ZoneFrame {
                    id: colFrame

                    required property int index
                    readonly property var entry: root.columns[index] ?? ({})
                    readonly property bool picked: index === root.selected
                    readonly property bool isTabbed: Number(entry.display ?? 0) === 1
                    readonly property real modelWidth: Number(entry.width ?? 0.5)
                    readonly property bool later: (root._starts[index] ?? 0) >= 0.999

                    property real _dragWidth: 0.5

                    readonly property real _startFrac: root._starts[index] ?? 0
                    readonly property var _place: root.vertical ? EditorGeometry.zoneFrame(0, _startFrac, 1, modelWidth, root.frame.width, root.frame.height, root.gap, root.gap, root.gap, root.gap, root.gap, 1, root._totalSpan) : EditorGeometry.zoneFrame(_startFrac, 0, modelWidth, 1, root.frame.width, root.frame.height, root.gap, root.gap, root.gap, root.gap, root.gap, root._totalSpan, 1)

                    objectName: "stripColumn_" + index
                    x: _place.x
                    y: _place.y
                    width: _place.width
                    height: _place.height
                    z: picked ? root.columnCount + 1 : index + 1
                    label: Math.round(modelWidth * 100) + "%"
                    active: picked
                    opacity: later ? 0.5 : 1

                    TapHandler {
                        onTapped: {
                            root.selected = colFrame.index;
                            root.canvasInteracted();
                        }
                    }

                    Icon {
                        objectName: "stripColumnModeIcon"
                        x: Metrics.space12
                        y: Metrics.space12
                        name: colFrame.isTabbed ? "tabs" : "layers"
                        size: Metrics.iconSmall
                        color: colFrame.picked ? Theme.accent : Theme.muted
                    }

                    Loader {
                        x: root.vertical ? (parent.width - width) / 2 : parent.width - width / 2 + root.gap / 2
                        y: root.vertical ? parent.height - height / 2 + root.gap / 2 : (parent.height - height) / 2
                        active: root.editable && colFrame.picked

                        sourceComponent: SplitHandle {
                            objectName: "stripSplitHandle"
                            orientation: root.vertical ? Qt.Horizontal : Qt.Vertical
                            label: qsTr("Size of column %1").arg(colFrame.index + 1)

                            Component.onDestruction: {
                                if (pressed)
                                    root._handleDragging = false;
                            }

                            onPressedChanged: {
                                root._handleDragging = pressed;
                                if (pressed) {
                                    colFrame._dragWidth = colFrame.modelWidth;
                                    if (root.templateModel)
                                        root.templateModel.beginWidthDrag();
                                }
                            }

                            onMoved: delta => {
                                if (!root.editable || !root.templateModel || root._along <= 0)
                                    return;
                                if (!root._handleDragging) {
                                    root._handleDragging = true;
                                    colFrame._dragWidth = colFrame.modelWidth;
                                    root.templateModel.beginWidthDrag();
                                }
                                colFrame._dragWidth = EditorGeometry.clamp(colFrame._dragWidth + delta / root._along, root._propMin, root._propMax);
                                root.templateModel.setColumnWidth(colFrame.index, colFrame._dragWidth, true);
                            }

                            onNudged: direction => {
                                if (!root.editable || !root.templateModel)
                                    return;
                                root.templateModel.beginWidthDrag();
                                root.templateModel.setColumnWidth(colFrame.index, EditorGeometry.clamp(colFrame.modelWidth + direction * root._keyResizeStep, root._propMin, root._propMax), true);
                            }
                        }
                    }

                    Loader {
                        x: root.vertical ? parent.width - width - Metrics.space12 : Math.round(EditorGeometry.clamp((parent.width - width) / 2, Metrics.space4 - colFrame.x, stripContent.width - width - Metrics.space4 - colFrame.x))
                        y: root.vertical ? Math.round(EditorGeometry.clamp((parent.height - height) / 2, Metrics.space4 - colFrame.y, stripContent.height - height - Metrics.space4 - colFrame.y)) : parent.height - height - Metrics.space12
                        active: root.editable && colFrame.picked

                        sourceComponent: ZoneTools {
                            objectName: "stripColumnTools"
                            tools: [
                                {
                                    "id": "start",
                                    "icon": root.vertical ? "chevronUp" : "chevronLeft",
                                    "text": qsTr("Move toward the start"),
                                    "enabled": colFrame.index > 0
                                },
                                {
                                    "id": "end",
                                    "icon": root.vertical ? "chevronDown" : "chevronRight",
                                    "text": qsTr("Move toward the end"),
                                    "enabled": colFrame.index < root.columnCount - 1
                                },
                                {
                                    "line": true
                                },
                                {
                                    "id": "mode",
                                    "icon": colFrame.isTabbed ? "layers" : "tabs",
                                    "text": colFrame.isTabbed ? qsTr("Put the windows one above the other") : qsTr("Show the windows as tabs")
                                },
                                {
                                    "id": "remove",
                                    "icon": "trash",
                                    "text": qsTr("Remove the column")
                                }
                            ]
                            onPicked: id => {
                                const idx = colFrame.index;
                                Qt.callLater(() => root._act(idx, id));
                            }
                        }
                    }
                }
            }
        }
    }
}
