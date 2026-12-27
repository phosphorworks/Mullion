// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Phosphor.Design
import "EditorGeometry.js" as EditorGeometry

// All 7 fused ShellBody panels matching 08-Editor 02-Panels.qml and 04-Template.qml:
// "screens", "templates", "snap", "settings" (layout or template), "show", "more", "keys".
Item {
    id: root

    required property var editorController
    required property string panel
    required property bool isTemplate
    required property bool editable

    signal opened(string panelName)
    signal actionRequested(string actionId)
    signal closed

    readonly property var _gaps: editorController ? editorController.gaps : null
    readonly property var _template: editorController ? editorController.scrollingTemplate : null

    readonly property Component _current: panel === "screens" ? screensComp : panel === "templates" ? templatesComp : panel === "snap" ? snapComp : panel === "settings" ? (isTemplate ? stripSettingsComp : layoutSettingsComp) : panel === "show" ? showComp : panel === "more" ? moreComp : panel === "keys" ? keysComp : null

    readonly property var _starts: [
        {
            "name": qsTr("Columns 2"),
            "type": "columns",
            "cols": 2,
            "rows": 1,
            "zones": [[0, 0, 0.5, 1], [0.5, 0, 0.5, 1]]
        },
        {
            "name": qsTr("Columns 3"),
            "type": "columns",
            "cols": 3,
            "rows": 1,
            "zones": [[0, 0, 1 / 3, 1], [1 / 3, 0, 1 / 3, 1], [2 / 3, 0, 1 / 3, 1]]
        },
        {
            "name": qsTr("Rows 2"),
            "type": "rows",
            "cols": 1,
            "rows": 2,
            "zones": [[0, 0, 1, 0.5], [0, 0.5, 1, 0.5]]
        },
        {
            "name": qsTr("Grid 2 x 2"),
            "type": "grid",
            "cols": 2,
            "rows": 2,
            "zones": [[0, 0, 0.5, 0.5], [0.5, 0, 0.5, 0.5], [0, 0.5, 0.5, 0.5], [0.5, 0.5, 0.5, 0.5]]
        },
        {
            "name": qsTr("Grid 3 x 2"),
            "type": "grid",
            "cols": 3,
            "rows": 2,
            "zones": [[0, 0, 1 / 3, 0.5], [1 / 3, 0, 1 / 3, 0.5], [2 / 3, 0, 1 / 3, 0.5], [0, 0.5, 1 / 3, 0.5], [1 / 3, 0.5, 1 / 3, 0.5], [2 / 3, 0.5, 1 / 3, 0.5]]
        },
        {
            "name": qsTr("Priority"),
            "type": "priority",
            "cols": 2,
            "rows": 2,
            "zones": [[0, 0, 0.6, 1], [0.6, 0, 0.4, 0.5], [0.6, 0.5, 0.4, 0.5]]
        },
        {
            "name": qsTr("Focus"),
            "type": "focus",
            "cols": 3,
            "rows": 1,
            "zones": [[0, 0, 0.2, 1], [0.2, 0, 0.6, 1], [0.8, 0, 0.2, 1]]
        }
    ]

    readonly property var _shortcutEntries: {
        const ctrl = editorController;
        const splitH = EditorGeometry.shortcutKeys(ctrl ? ctrl.editorSplitHorizontalShortcut : "Ctrl+Shift+H");
        const splitV = EditorGeometry.shortcutKeys(ctrl ? ctrl.editorSplitVerticalShortcut : "Ctrl+Alt+V");
        const fillKeys = EditorGeometry.shortcutKeys(ctrl ? ctrl.editorFillShortcut : "Ctrl+Shift+F");
        const dupKeys = EditorGeometry.shortcutKeys(ctrl ? ctrl.editorDuplicateShortcut : "Ctrl+D");

        if (isTemplate) {
            const vertical = ctrl ? ctrl.templatePreviewVertical : false;
            const along = vertical ? [qsTr("Up / Down")] : [qsTr("Left / Right")];
            return [[qsTr("Select column"), along], [qsTr("Resize column"), [qsTr("Shift")].concat(along)], [qsTr("Move column"), [qsTr("Ctrl")].concat(along)], [qsTr("Remove column"), [qsTr("Del")]], [qsTr("Save"), ["Ctrl", "S"]], [qsTr("Close"), ["Esc"]], [qsTr("Undo"), ["Ctrl", "Z"]], [qsTr("Redo"), ["Ctrl", "Shift", "Z"]], [qsTr("Hide the bar"), ["F11"]], [qsTr("Shortcuts"), ["F1"]]];
        }

        const entries = [[qsTr("Add a zone"), [qsTr("Double click")]], [qsTr("Select more zones"), ["Ctrl", qsTr("Click")]], [qsTr("Select with a frame"), [qsTr("Drag")]]];
        const modMask = ctrl ? ctrl.snapOverrideModifier : Qt.ShiftModifier;
        if (modMask !== 0) {
            const modKeys = [];
            if ((modMask & Qt.ControlModifier) !== 0)
                modKeys.push("Ctrl");
            if ((modMask & Qt.AltModifier) !== 0)
                modKeys.push("Alt");
            if ((modMask & Qt.ShiftModifier) !== 0)
                modKeys.push("Shift");
            if ((modMask & Qt.MetaModifier) !== 0)
                modKeys.push("Meta");
            if (modKeys.length > 0) {
                modKeys.push(qsTr("Drag"));
                entries.push([qsTr("Move with no stop"), modKeys]);
            }
        }
        return entries.concat([[qsTr("Save"), ["Ctrl", "S"]], [qsTr("Close"), ["Esc"]], [qsTr("Undo"), ["Ctrl", "Z"]], [qsTr("Redo"), ["Ctrl", "Shift", "Z"]], [qsTr("Select all zones"), ["Ctrl", "A"]], [qsTr("Next zone"), ["Ctrl", "Tab"]], [qsTr("Move the zone"), [qsTr("Arrows")]], [qsTr("Change the size"), ["Shift", qsTr("Arrows")]], [qsTr("Split into rows"), splitH], [qsTr("Split into columns"), splitV], [qsTr("Fill free space"), fillKeys], [qsTr("Duplicate"), dupKeys], [qsTr("Delete"), ["Del"]], [qsTr("Hide the bar"), ["F11"]]]);
    }

    objectName: "editorPanels"
    width: slot.item ? slot.item.width : 0
    implicitHeight: slot.item ? slot.item.height : 0

    Loader {
        id: slot

        objectName: "panelSlot"
        sourceComponent: root._current
    }

    // Keep clicks inside the open drawer from dismissing it.
    TapHandler {
        gesturePolicy: TapHandler.WithinBounds
    }

    // 1. Screens panel
    Component {
        id: screensComp

        Item {
            objectName: "screensPanel"
            width: 380
            height: map.height + 2 * Metrics.pad

            ScreenMap {
                id: map

                objectName: "editorScreenMap"
                x: Metrics.pad
                y: Metrics.pad
                width: parent.width - 2 * Metrics.pad
                height: 150
                autoSelect: false
                label: qsTr("Screen of the editor")
                screens: root.editorController ? root.editorController.screenModel : []
                current: root.editorController ? root.editorController.targetScreen : ""
                onPicked: id => {
                    if (root.editorController)
                        root.editorController.targetScreen = id;
                    root.closed();
                }
            }
        }
    }

    // 2. Templates panel (7 starter zone layouts)
    Component {
        id: templatesComp

        Item {
            objectName: "templatesPanel"
            width: cards.width + 2 * Metrics.pad
            height: cards.height + 2 * Metrics.pad
            enabled: root.editable

            Grid {
                id: cards

                x: Metrics.pad
                y: Metrics.pad
                columns: 4
                spacing: Metrics.gap

                Repeater {
                    model: root._starts

                    LayoutCard {
                        required property var modelData
                        required property int index

                        objectName: "templateCard_" + index
                        previewWidth: 116
                        text: modelData.name
                        zones: EditorGeometry.templatePreviewZones(modelData.zones)
                        onClicked: {
                            if (root.editorController)
                                root.editorController.applyTemplate(modelData.type, modelData.cols, modelData.rows);
                            root.closed();
                        }
                    }
                }
            }
        }
    }

    // 3. Snap panel
    Component {
        id: snapComp

        Column {
            objectName: "snapPanel"
            width: 360
            padding: Metrics.pad
            spacing: Metrics.gapLoose
            enabled: root.editable

            SettingGroup {
                width: parent.width - 2 * Metrics.pad

                SettingRow {
                    text: qsTr("Edges of zones")

                    Switch {
                        objectName: "edgeSnapSwitch"
                        Accessible.name: qsTr("Edges of zones")
                        onToggled: {
                            if (root.editorController)
                                root.editorController.edgeSnappingEnabled = checked;
                        }

                        Binding on checked {
                            value: root.editorController ? root.editorController.edgeSnappingEnabled : true
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Grid")

                    Switch {
                        id: gridSwitch

                        objectName: "gridSnapSwitch"
                        Accessible.name: qsTr("Grid")
                        onToggled: {
                            if (root.editorController)
                                root.editorController.gridSnappingEnabled = checked;
                        }

                        Binding on checked {
                            value: root.editorController ? root.editorController.gridSnappingEnabled : true
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Step across")
                    enabled: gridSwitch.checked

                    Slider {
                        id: snapXSlider

                        objectName: "snapIntervalXSlider"
                        implicitWidth: 130
                        from: root.editorController ? Math.round(root.editorController.snapIntervalMin * 100) : 1
                        to: root.editorController ? Math.round(root.editorController.snapIntervalMax * 100) : 50
                        stepSize: 1
                        suffix: "%"
                        Accessible.name: qsTr("Step across")
                        onMoved: {
                            if (root.editorController)
                                root.editorController.snapIntervalX = Math.round(value) / 100;
                        }

                        Binding on value {
                            value: root.editorController ? Math.round(root.editorController.snapIntervalX * 100) : 10
                            when: !snapXSlider.pressed
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Step down")
                    enabled: gridSwitch.checked

                    Slider {
                        id: snapYSlider

                        objectName: "snapIntervalYSlider"
                        implicitWidth: 130
                        from: root.editorController ? Math.round(root.editorController.snapIntervalMin * 100) : 1
                        to: root.editorController ? Math.round(root.editorController.snapIntervalMax * 100) : 50
                        stepSize: 1
                        suffix: "%"
                        Accessible.name: qsTr("Step down")
                        onMoved: {
                            if (root.editorController)
                                root.editorController.snapIntervalY = Math.round(value) / 100;
                        }

                        Binding on value {
                            value: root.editorController ? Math.round(root.editorController.snapIntervalY * 100) : 10
                            when: !snapYSlider.pressed
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Grid lines")
                    enabled: gridSwitch.checked

                    Switch {
                        objectName: "gridLinesSwitch"
                        Accessible.name: qsTr("Grid lines")
                        onToggled: {
                            if (root.editorController)
                                root.editorController.gridOverlayVisible = checked;
                        }

                        Binding on checked {
                            value: root.editorController ? root.editorController.gridOverlayVisible : true
                        }
                    }
                }
            }
        }
    }

    // 4a. Layout settings panel
    Component {
        id: layoutSettingsComp

        Column {
            objectName: "layoutSettingsPanel"
            width: 440
            padding: Metrics.pad
            spacing: Metrics.gapLoose
            enabled: root.editable

            SettingGroup {
                width: parent.width - 2 * Metrics.pad

                SettingRow {
                    text: qsTr("Gap between zones")
                    modified: root._gaps ? root._gaps.hasZonePaddingOverride : false
                    onReset: {
                        if (root._gaps)
                            root._gaps.clearZonePaddingOverride();
                    }

                    SpinBox {
                        objectName: "zonePaddingSpin"
                        from: 0
                        to: root._gaps ? root._gaps.zonePaddingMax : 200
                        suffix: "px"
                        Accessible.name: qsTr("Gap between zones")
                        onValueModified: {
                            if (root._gaps)
                                root._gaps.zonePadding = value;
                        }

                        Binding on value {
                            value: root._gaps ? (root._gaps.hasZonePaddingOverride ? root._gaps.zonePadding : root._gaps.globalZonePadding) : 8
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Gap at screen edges")
                    visible: !(root._gaps && root._gaps.usePerSideOuterGap)
                    modified: root._gaps ? root._gaps.hasOuterGapOverride : false
                    onReset: {
                        if (root._gaps)
                            root._gaps.clearOuterGapOverride();
                    }

                    SpinBox {
                        objectName: "outerGapSpin"
                        from: 0
                        to: root._gaps ? root._gaps.outerGapMax : 200
                        suffix: "px"
                        Accessible.name: qsTr("Gap at screen edges")
                        onValueModified: {
                            if (root._gaps)
                                root._gaps.outerGap = value;
                        }

                        Binding on value {
                            value: root._gaps ? (root._gaps.hasOuterGapOverride ? root._gaps.outerGap : root._gaps.globalOuterGap) : 8
                        }
                    }
                }

                SettingRow {
                    text: qsTr("A gap for each edge")

                    Switch {
                        objectName: "perSideOuterGapSwitch"
                        Accessible.name: qsTr("A gap for each edge")
                        onToggled: {
                            if (root._gaps)
                                root._gaps.usePerSideOuterGap = checked;
                        }

                        Binding on checked {
                            value: root._gaps ? root._gaps.usePerSideOuterGap : false
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Top")
                    visible: root._gaps ? root._gaps.usePerSideOuterGap : false
                    modified: root._gaps ? root._gaps.outerGapTop >= 0 : false
                    onReset: {
                        if (root._gaps)
                            root._gaps.outerGapTop = -1;
                    }

                    SpinBox {
                        objectName: "outerGapTopSpin"
                        from: 0
                        to: root._gaps ? root._gaps.outerGapMax : 200
                        suffix: "px"
                        Accessible.name: qsTr("Top")
                        onValueModified: {
                            if (root._gaps)
                                root._gaps.outerGapTop = value;
                        }

                        Binding on value {
                            value: root._gaps ? (root._gaps.outerGapTop >= 0 ? root._gaps.outerGapTop : (root._gaps.globalUsePerSideOuterGap ? root._gaps.globalOuterGapTop : root._gaps.globalOuterGap)) : 8
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Bottom")
                    visible: root._gaps ? root._gaps.usePerSideOuterGap : false
                    modified: root._gaps ? root._gaps.outerGapBottom >= 0 : false
                    onReset: {
                        if (root._gaps)
                            root._gaps.outerGapBottom = -1;
                    }

                    SpinBox {
                        objectName: "outerGapBottomSpin"
                        from: 0
                        to: root._gaps ? root._gaps.outerGapMax : 200
                        suffix: "px"
                        Accessible.name: qsTr("Bottom")
                        onValueModified: {
                            if (root._gaps)
                                root._gaps.outerGapBottom = value;
                        }

                        Binding on value {
                            value: root._gaps ? (root._gaps.outerGapBottom >= 0 ? root._gaps.outerGapBottom : (root._gaps.globalUsePerSideOuterGap ? root._gaps.globalOuterGapBottom : root._gaps.globalOuterGap)) : 8
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Left")
                    visible: root._gaps ? root._gaps.usePerSideOuterGap : false
                    modified: root._gaps ? root._gaps.outerGapLeft >= 0 : false
                    onReset: {
                        if (root._gaps)
                            root._gaps.outerGapLeft = -1;
                    }

                    SpinBox {
                        objectName: "outerGapLeftSpin"
                        from: 0
                        to: root._gaps ? root._gaps.outerGapMax : 200
                        suffix: "px"
                        Accessible.name: qsTr("Left")
                        onValueModified: {
                            if (root._gaps)
                                root._gaps.outerGapLeft = value;
                        }

                        Binding on value {
                            value: root._gaps ? (root._gaps.outerGapLeft >= 0 ? root._gaps.outerGapLeft : (root._gaps.globalUsePerSideOuterGap ? root._gaps.globalOuterGapLeft : root._gaps.globalOuterGap)) : 8
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Right")
                    visible: root._gaps ? root._gaps.usePerSideOuterGap : false
                    modified: root._gaps ? root._gaps.outerGapRight >= 0 : false
                    onReset: {
                        if (root._gaps)
                            root._gaps.outerGapRight = -1;
                    }

                    SpinBox {
                        objectName: "outerGapRightSpin"
                        from: 0
                        to: root._gaps ? root._gaps.outerGapMax : 200
                        suffix: "px"
                        Accessible.name: qsTr("Right")
                        onValueModified: {
                            if (root._gaps)
                                root._gaps.outerGapRight = value;
                        }

                        Binding on value {
                            value: root._gaps ? (root._gaps.outerGapRight >= 0 ? root._gaps.outerGapRight : (root._gaps.globalUsePerSideOuterGap ? root._gaps.globalOuterGapRight : root._gaps.globalOuterGap)) : 8
                        }
                    }
                }
            }

            SettingGroup {
                width: parent.width - 2 * Metrics.pad

                SettingRow {
                    text: qsTr("Overlay")
                    modified: root.editorController ? root.editorController.hasOverlayDisplayModeOverride : false
                    onReset: {
                        if (root.editorController)
                            root.editorController.clearOverlayDisplayModeOverride();
                    }

                    Segmented {
                        objectName: "layoutOverlaySelector"
                        label: qsTr("Overlay of the zones")
                        options: [
                            {
                                "value": -1,
                                "text": qsTr("All layouts")
                            },
                            {
                                "value": 0,
                                "text": qsTr("Full")
                            },
                            {
                                "value": 1,
                                "text": qsTr("Compact")
                            }
                        ]
                        onPicked: val => {
                            if (root.editorController)
                                root.editorController.overlayDisplayMode = Number(val);
                        }

                        Binding on value {
                            value: root.editorController ? root.editorController.overlayDisplayMode : -1
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Screen shape")

                    Segmented {
                        objectName: "aspectRatioSelector"
                        label: qsTr("Screen shape")
                        options: [
                            {
                                "value": 0,
                                "text": qsTr("Any")
                            },
                            {
                                "value": 1,
                                "text": "16:9"
                            },
                            {
                                "value": 2,
                                "text": "21:9"
                            },
                            {
                                "value": 3,
                                "text": "32:9"
                            },
                            {
                                "value": 4,
                                "text": "9:16"
                            }
                        ]
                        onPicked: val => {
                            if (root.editorController)
                                root.editorController.aspectRatioClass = Number(val);
                        }

                        Binding on value {
                            value: root.editorController ? root.editorController.aspectRatioClass : 0
                        }
                    }
                }
            }

            SettingGroup {
                width: parent.width - 2 * Metrics.pad

                SettingRow {
                    text: qsTr("Area behind panels")

                    Switch {
                        objectName: "fullScreenGeometrySwitch"
                        Accessible.name: qsTr("Area behind panels")
                        onToggled: {
                            if (root.editorController)
                                root.editorController.useFullScreenGeometry = checked;
                        }

                        Binding on checked {
                            value: root.editorController ? root.editorController.useFullScreenGeometry : false
                        }
                    }
                }

                SettingRow {
                    text: qsTr("Fixed sizes in physical pixels")

                    Switch {
                        objectName: "fixedDevicePixelsSwitch"
                        Accessible.name: qsTr("Fixed sizes in physical pixels")
                        onToggled: {
                            if (root.editorController)
                                root.editorController.fixedGeometryInDevicePixels = checked;
                        }

                        Binding on checked {
                            value: root.editorController ? root.editorController.fixedGeometryInDevicePixels : false
                        }
                    }
                }
            }
        }
    }

    // 4b. Scrolling template settings panel
    Component {
        id: stripSettingsComp

        Column {
            id: stripRoot

            readonly property var tpl: root._template
            readonly property var consts: tpl ? tpl.scrollingConstants() : ({})
            readonly property int widthKind: tpl ? tpl.defaultWidthKind : 0
            readonly property var presetWidths: tpl ? tpl.presetWidths : []

            objectName: "templateSettingsPanel"
            width: 460
            padding: Metrics.pad
            spacing: Metrics.gapLoose
            enabled: root.editable

            Loader {
                width: stripRoot.width - 2 * Metrics.pad
                active: stripRoot.tpl !== null && stripRoot.tpl.isSystem
                visible: active

                sourceComponent: InlineMessage {
                    objectName: "systemTemplateNotice"
                    text: qsTr("This template comes with the app. A change makes a copy that is yours.")
                }
            }

            TextField {
                id: descField

                objectName: "templateDescriptionField"
                width: stripRoot.width - 2 * Metrics.pad
                placeholderText: qsTr("Description")
                maximumLength: stripRoot.consts.descriptionMaxLength ?? 500
                Accessible.name: qsTr("Description")
                onTextEdited: {
                    if (stripRoot.tpl)
                        stripRoot.tpl.description = text;
                }

                Binding {
                    target: descField
                    property: "text"
                    value: stripRoot.tpl ? stripRoot.tpl.description : ""
                    when: !descField.activeFocus
                }
            }

            SettingSection {
                width: stripRoot.width - 2 * Metrics.pad
                text: qsTr("Later columns")

                SettingGroup {
                    width: parent.width

                    SettingRow {
                        text: qsTr("Width")

                        Segmented {
                            objectName: "templateWidthKindSelector"
                            label: qsTr("Width of a later column")
                            options: [
                                {
                                    "value": 0,
                                    "text": qsTr("Share")
                                },
                                {
                                    "value": 1,
                                    "text": qsTr("Pixels")
                                },
                                {
                                    "value": 2,
                                    "text": qsTr("Window")
                                },
                                {
                                    "value": 3,
                                    "text": qsTr("Preset")
                                }
                            ]
                            onPicked: val => {
                                if (stripRoot.tpl)
                                    stripRoot.tpl.defaultWidthKind = Number(val);
                            }

                            Binding on value {
                                value: stripRoot.tpl ? stripRoot.tpl.defaultWidthKind : 0
                            }
                        }
                    }

                    SettingRow {
                        text: qsTr("Share of the screen")
                        visible: stripRoot.tpl !== null && stripRoot.tpl.defaultWidthKind === 0

                        SpinBox {
                            objectName: "templateShareSpin"
                            from: Math.round((stripRoot.consts.proportionMin ?? 0.05) * 100)
                            to: Math.round((stripRoot.consts.proportionMax ?? 1.0) * 100)
                            suffix: "%"
                            Accessible.name: qsTr("Share of the screen")
                            onValueModified: {
                                if (stripRoot.tpl)
                                    stripRoot.tpl.defaultWidthValue = value / 100;
                            }

                            Binding on value {
                                value: stripRoot.tpl ? Math.round(stripRoot.tpl.defaultWidthValue * 100) : 50
                            }
                        }
                    }

                    SettingRow {
                        text: qsTr("Width in pixels")
                        visible: stripRoot.tpl !== null && stripRoot.tpl.defaultWidthKind === 1

                        SpinBox {
                            objectName: "templatePixelsSpin"
                            from: stripRoot.consts.fixedMin ?? 100
                            to: stripRoot.consts.fixedMax ?? 10000
                            stepSize: 50
                            suffix: "px"
                            Accessible.name: qsTr("Width in pixels")
                            onValueModified: {
                                if (stripRoot.tpl)
                                    stripRoot.tpl.defaultWidthValue = value;
                            }

                            Binding on value {
                                value: stripRoot.tpl ? Math.round(stripRoot.tpl.defaultWidthValue) : 800
                            }
                        }
                    }

                    SettingRow {
                        text: qsTr("Width preset")
                        visible: stripRoot.tpl !== null && stripRoot.tpl.defaultWidthKind === 3 && stripRoot.tpl.presetWidths.length > 0

                        SpinBox {
                            objectName: "templatePresetIndexSpin"
                            from: 0
                            to: stripRoot.tpl ? Math.max(0, stripRoot.tpl.presetWidths.length - 1) : 0
                            editable: false
                            textFromValue: {
                                const list = stripRoot.presetWidths || [];
                                return (val, loc) => {
                                    if (val >= 0 && val < list.length)
                                        return Math.round(Number(list[val]) * 100) + "%";
                                    return String(val + 1);
                                };
                            }
                            Accessible.name: qsTr("Width preset")
                            onValueModified: {
                                if (stripRoot.tpl)
                                    stripRoot.tpl.defaultPresetIndex = value;
                            }

                            Binding on value {
                                value: stripRoot.tpl ? stripRoot.tpl.defaultPresetIndex : 0
                            }
                        }
                    }

                    SettingRow {
                        text: qsTr("Windows")

                        Segmented {
                            objectName: "templateDefaultDisplaySelector"
                            label: qsTr("Windows of a later column")
                            options: [
                                {
                                    "value": 0,
                                    "text": qsTr("Stacked")
                                },
                                {
                                    "value": 1,
                                    "text": qsTr("Tabbed")
                                }
                            ]
                            onPicked: val => {
                                if (stripRoot.tpl)
                                    stripRoot.tpl.defaultDisplay = Number(val);
                            }

                            Binding on value {
                                value: stripRoot.tpl ? stripRoot.tpl.defaultDisplay : 0
                            }
                        }
                    }
                }
            }

            Loader {
                width: stripRoot.width - 2 * Metrics.pad
                active: stripRoot.widthKind === 3 && stripRoot.presetWidths.length === 0
                visible: active

                sourceComponent: InlineMessage {
                    objectName: "emptyPresetWarning"
                    kind: "warning"
                    text: qsTr("A later column takes a width preset, and the template has none. Add a width.")
                }
            }

            SettingSection {
                width: stripRoot.width - 2 * Metrics.pad
                text: qsTr("Size presets")

                SettingGroup {
                    width: parent.width

                    SettingRow {
                        text: qsTr("Widths")

                        PresetChipRow {
                            objectName: "presetWidthsRow"
                            label: qsTr("Widths")
                            minPercent: Math.round((stripRoot.consts.proportionMin ?? 0.05) * 100)
                            maxPercent: Math.round((stripRoot.consts.proportionMax ?? 1.0) * 100)
                            maxCount: stripRoot.consts.maxTemplateColumns ?? 16
                            dedupeEpsilon: stripRoot.consts.fractionDedupeEpsilon ?? 0.01
                            values: stripRoot.tpl ? stripRoot.tpl.presetWidths : []
                            onEdited: vals => {
                                if (stripRoot.tpl)
                                    stripRoot.tpl.presetWidths = vals;
                            }
                        }
                    }

                    SettingRow {
                        text: qsTr("Heights")

                        PresetChipRow {
                            objectName: "presetHeightsRow"
                            label: qsTr("Heights")
                            minPercent: Math.round((stripRoot.consts.proportionMin ?? 0.05) * 100)
                            maxPercent: Math.round((stripRoot.consts.proportionMax ?? 1.0) * 100)
                            maxCount: stripRoot.consts.maxTemplateColumns ?? 16
                            dedupeEpsilon: stripRoot.consts.fractionDedupeEpsilon ?? 0.01
                            values: stripRoot.tpl ? stripRoot.tpl.presetHeights : []
                            onEdited: vals => {
                                if (stripRoot.tpl)
                                    stripRoot.tpl.presetHeights = vals;
                            }
                        }
                    }
                }
            }
        }
    }

    // 5. Show (visibility filtering) panel
    Component {
        id: showComp

        Column {
            id: showRoot

            readonly property var ctrl: root.editorController
            readonly property var screensList: ctrl ? ctrl.screenModel : []
            readonly property var desktopsList: {
                if (!ctrl)
                    return [];
                if (ctrl.desktopsModel && ctrl.desktopsModel.length > 0)
                    return ctrl.desktopsModel;
                const count = ctrl.virtualDesktopCount;
                const fallback = [];
                for (let i = 1; i <= count; ++i) {
                    fallback.push({
                        "number": i,
                        "name": qsTr("Desktop %1").arg(i)
                    });
                }
                return fallback;
            }
            readonly property bool showActivities: ctrl !== null && ctrl.hasActivities && ctrl.activitiesAvailable && ctrl.availableActivities.length > 0

            objectName: "showPanel"
            width: 320
            padding: Metrics.pad
            spacing: Metrics.gapLoose
            enabled: root.editable

            SettingSection {
                width: showRoot.width - 2 * Metrics.pad
                visible: showRoot.screensList.length > 0
                text: qsTr("Screens")

                Column {
                    width: parent.width

                    Repeater {
                        model: showRoot.screensList

                        ListRow {
                            required property var modelData
                            required property int index

                            readonly property string screenId: modelData.id ?? modelData.name ?? ""

                            objectName: "showScreenRow_" + index
                            width: parent.width
                            icon: "screen"
                            text: modelData.displayName || modelData.name || screenId
                            selected: {
                                const list = showRoot.ctrl ? showRoot.ctrl.allowedScreens : [];
                                return list.length === 0 || list.includes(screenId);
                            }
                            onClicked: {
                                if (showRoot.ctrl)
                                    showRoot.ctrl.toggleScreenAllowed(screenId);
                            }
                        }
                    }
                }
            }

            SettingSection {
                width: showRoot.width - 2 * Metrics.pad
                visible: showRoot.desktopsList.length > 0
                text: qsTr("Desktops")

                Column {
                    width: parent.width

                    Repeater {
                        model: showRoot.desktopsList

                        ListRow {
                            required property var modelData
                            required property int index

                            readonly property int desktopNum: Number(modelData.number ?? (index + 1))

                            objectName: "showDesktopRow_" + index
                            width: parent.width
                            icon: "window"
                            text: modelData.name && modelData.name !== "" ? modelData.name : qsTr("Desktop %1").arg(desktopNum)
                            selected: {
                                const list = showRoot.ctrl ? showRoot.ctrl.allowedDesktops : [];
                                return list.length === 0 || list.includes(desktopNum);
                            }
                            onClicked: {
                                if (showRoot.ctrl)
                                    showRoot.ctrl.toggleDesktopAllowed(desktopNum);
                            }
                        }
                    }
                }
            }

            SettingSection {
                objectName: "showActivitiesSection"
                width: showRoot.width - 2 * Metrics.pad
                visible: showRoot.showActivities
                text: qsTr("Activities")

                Column {
                    width: parent.width

                    Repeater {
                        model: showRoot.ctrl ? showRoot.ctrl.availableActivities : []

                        ListRow {
                            required property var modelData
                            required property int index

                            readonly property string actId: modelData.id ?? ""

                            objectName: "showActivityRow_" + index
                            width: parent.width
                            icon: "layers"
                            text: modelData.name || actId
                            selected: {
                                const list = showRoot.ctrl ? showRoot.ctrl.allowedActivities : [];
                                return list.length === 0 || list.includes(actId);
                            }
                            onClicked: {
                                if (showRoot.ctrl)
                                    showRoot.ctrl.toggleActivityAllowed(actId);
                            }
                        }
                    }
                }
            }
        }
    }

    // 6. More actions panel
    Component {
        id: moreComp

        Column {
            id: moreRoot

            readonly property bool isSaved: root.editorController ? root.editorController.saved : false

            objectName: "morePanel"
            width: 300
            padding: Metrics.pad
            spacing: Metrics.gapLoose

            Column {
                width: moreRoot.width - 2 * Metrics.pad

                ListRow {
                    objectName: "moreImportRow"
                    width: parent.width
                    visible: !root.isTemplate && root.editable
                    icon: "download"
                    text: qsTr("Import")
                    onClicked: root.actionRequested("import")
                }

                ListRow {
                    objectName: "moreExportRow"
                    width: parent.width
                    visible: !root.isTemplate
                    icon: "upload"
                    text: qsTr("Export")
                    enabled: moreRoot.isSaved
                    value: moreRoot.isSaved ? "" : qsTr("Save first")
                    onClicked: root.actionRequested("export")
                }

                ListRow {
                    objectName: "moreShortcutsRow"
                    width: parent.width
                    icon: "keyboard"
                    text: qsTr("Shortcuts")
                    value: "F1"
                    onClicked: root.opened("keys")
                }

                ListRow {
                    objectName: "moreHideBarRow"
                    width: parent.width
                    icon: "fullscreen"
                    text: qsTr("Hide the bar")
                    value: "F11"
                    onClicked: root.actionRequested("hide")
                }
            }

            SettingGroup {
                width: moreRoot.width - 2 * Metrics.pad

                SettingRow {
                    text: qsTr("Desktop")

                    Slider {
                        id: desktopOpacitySlider

                        objectName: "desktopOpacitySlider"
                        implicitWidth: 120
                        from: 0
                        to: 100
                        stepSize: 1
                        suffix: "%"
                        Accessible.name: qsTr("How much of the desktop shows behind the editor")
                        onMoved: {
                            if (root.editorController)
                                root.editorController.backgroundOpacity = 1 - Math.round(value) / 100;
                        }

                        Binding on value {
                            value: root.editorController ? Math.round((1 - root.editorController.backgroundOpacity) * 100) : 30
                            when: !desktopOpacitySlider.pressed
                        }
                    }
                }
            }
        }
    }

    // 7. Shortcuts panel (opens inside More drawer)
    Component {
        id: keysComp

        Column {
            objectName: "keysPanel"
            width: 560
            padding: Metrics.pad
            spacing: Metrics.space8

            PanelHeader {
                objectName: "keysPanelHeader"
                width: parent.width - 2 * Metrics.pad
                text: qsTr("Shortcuts")
                onBack: root.opened("more")
            }

            Grid {
                width: parent.width - 2 * Metrics.pad
                columns: 2
                columnSpacing: Metrics.space20
                rowSpacing: Metrics.space2

                Repeater {
                    model: root._shortcutEntries

                    Item {
                        id: shortcutRow

                        required property var modelData

                        width: (parent.width - Metrics.space20) / 2
                        height: Metrics.controlHeight + Metrics.space4

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: shortcutRow.modelData[0]
                            textFormat: Text.PlainText
                            color: Theme.text
                            font.family: Metrics.fontUi
                            font.pixelSize: Metrics.textBody
                            font.weight: Metrics.weightBody
                        }

                        Row {
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Metrics.space4

                            Repeater {
                                model: shortcutRow.modelData[1]

                                Keycap {
                                    required property string modelData

                                    text: modelData
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
