// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Phosphor.Design
import "EditorGeometry.js" as EditorGeometry

// Floating zone properties card matching 08-Editor ZoneInspector.qml.
// Shows Zone & Colors tabs for single selection, or Colors-only for multi-select batch updates.
Rectangle {
    id: root

    required property var editorController
    property string tab: "zone"
    property bool pickerLeft: false
    property real windowHeight: 664
    property real cardY: 0
    property real minTopY: Metrics.space8

    // Index of the color button whose ColorPicker is open (0=highlight, 1=inactive, 2=border, -1=closed).
    property int picking: -1
    readonly property bool colorPickerOpen: picking >= 0 && ownColors && _tab === "colors"

    readonly property bool many: editorController !== null && editorController.selectionCount > 1
    readonly property string _tab: many ? "colors" : tab
    readonly property string zoneId: editorController ? editorController.selectedZoneId : ""
    readonly property var zone: (editorController && editorController.zonesVersion >= 0 && zoneId !== "") ? editorController.getZoneById(zoneId) : ({})
    readonly property bool fixed: (zone.geometryMode ?? 0) === 1
    readonly property size screenSize: editorController ? editorController.targetScreenSize : Qt.size(1920, 1080)
    readonly property bool ownColors: {
        if (!editorController || editorController.zonesVersion < 0)
            return false;
        const count = editorController.selectionCount;
        const ids = editorController.selectedZoneIds;
        if (count < 0 || !ids)
            return false;
        return many ? editorController.allSelectedUseCustomColors() : (zone.useCustomColors === true);
    }

    readonly property int zoneNumber: Number(zone.zoneNumber ?? 1)
    readonly property int zoneOverlayMode: zone.overlayDisplayMode !== undefined ? Number(zone.overlayDisplayMode) : -1
    readonly property color highlightColor: zone.highlightColor ? zone.highlightColor : Theme.accent
    readonly property color inactiveColor: zone.inactiveColor ? zone.inactiveColor : Theme.surface
    readonly property color borderColor: zone.borderColor ? zone.borderColor : Theme.line
    readonly property int activeOpacityPct: Math.round((zone.activeOpacity !== undefined ? Number(zone.activeOpacity) : 0.5) * 100)
    readonly property int inactiveOpacityPct: Math.round((zone.inactiveOpacity !== undefined ? Number(zone.inactiveOpacity) : 0.3) * 100)
    readonly property int borderWidthVal: Number(zone.borderWidth ?? 2)
    readonly property int borderRadiusVal: Number(zone.borderRadius ?? 8)

    property string nameError: ""
    property string numberError: ""
    property string _editingZoneId: ""
    property int _syncGen: 0

    function closeColorPicker() {
        picking = -1;
    }

    onZoneIdChanged: {
        nameError = "";
        numberError = "";
        picking = -1;
    }

    onOwnColorsChanged: {
        if (!ownColors)
            picking = -1;
    }

    on_TabChanged: {
        if (_tab !== "colors")
            picking = -1;
    }

    function _geomX(): int {
        if (fixed)
            return Math.round(Number(zone.fixedX ?? (Number(zone.x ?? 0) * screenSize.width)));
        return Math.round(Number(zone.x ?? 0) * 100);
    }

    function _geomY(): int {
        if (fixed)
            return Math.round(Number(zone.fixedY ?? (Number(zone.y ?? 0) * screenSize.height)));
        return Math.round(Number(zone.y ?? 0) * 100);
    }

    function _geomW(): int {
        if (fixed)
            return Math.round(Number(zone.fixedWidth ?? (Number(zone.width ?? 0.25) * screenSize.width)));
        return Math.round(Number(zone.width ?? 0.25) * 100);
    }

    function _geomH(): int {
        if (fixed)
            return Math.round(Number(zone.fixedHeight ?? (Number(zone.height ?? 0.25) * screenSize.height)));
        return Math.round(Number(zone.height ?? 0.25) * 100);
    }

    readonly property real _minZoneSize: editorController ? editorController.minZoneSize : 0.05
    readonly property int _minFixedZoneSize: editorController ? editorController.minFixedZoneSize : 50

    function _commitGeometry(nx: int, ny: int, nw: int, nh: int) {
        if (!editorController || zoneId === "")
            return;
        if (fixed) {
            editorController.updateZoneFixedGeometry(zoneId, nx, ny, Math.max(_minFixedZoneSize, nw), Math.max(_minFixedZoneSize, nh));
        } else {
            const w = Math.max(_minZoneSize, Math.min(1, nw / 100));
            const h = Math.max(_minZoneSize, Math.min(1, nh / 100));
            const x = Math.max(0, Math.min(1 - w, nx / 100));
            const y = Math.max(0, Math.min(1 - h, ny / 100));
            editorController.updateZoneGeometry(zoneId, x, y, w, h, true);
        }
        ++_syncGen;
    }

    objectName: "zoneInspector"
    width: fixed ? 400 : 348
    height: column.height + 2 * Metrics.space12
    radius: Metrics.radiusSurface
    color: Theme.surface
    border.width: Metrics.lineWidth
    border.color: Theme.line

    Connections {
        target: root.editorController
        enabled: root.editorController !== null

        function onZoneNameValidationError(id, error) {
            if (id === root.zoneId)
                root.nameError = error;
        }
        function onZoneNumberValidationError(id, error) {
            if (id === root.zoneId)
                root.numberError = error;
        }
    }

    // Single ColorPicker hosted beside the card (matching 08-Editor ZoneInspector.qml).
    Loader {
        id: colorPickerLoader

        objectName: "zoneColorPickerLoader"
        x: root.pickerLeft ? -width - Metrics.space8 : root.width + Metrics.space8
        y: Math.round(EditorGeometry.clamp(Metrics.space12, root.minTopY - root.cardY, Math.max(root.minTopY - root.cardY, root.windowHeight - height - Metrics.space8 - root.cardY)))
        active: root.colorPickerOpen

        sourceComponent: ColorPicker {
            id: pickerControl

            readonly property string colorKey: root.picking === 0 ? "highlightColor" : root.picking === 1 ? "inactiveColor" : "borderColor"
            readonly property color modelColor: root.picking === 0 ? root.highlightColor : root.picking === 1 ? root.inactiveColor : root.borderColor

            objectName: "zoneColorPicker"
            alpha: true
            onEdited: {
                if (root.editorController)
                    root.editorController.updateSelectedZonesColor(colorKey, EditorGeometry.colorToHexArgb(color));
            }

            Binding on color {
                value: pickerControl.modelColor
            }
        }
    }

    // Consume clicks inside the card so they do not fall through to the canvas.
    TapHandler {
        gesturePolicy: TapHandler.WithinBounds
    }

    Column {
        id: column

        x: Metrics.space12
        y: Metrics.space12
        width: parent.width - 2 * Metrics.space12
        spacing: Metrics.space12

        Segmented {
            id: tabSelector

            objectName: "inspectorTabSelector"
            visible: !root.many
            label: qsTr("Group of properties")
            options: [
                {
                    "value": "zone",
                    "text": qsTr("Zone")
                },
                {
                    "value": "colors",
                    "text": qsTr("Colors")
                }
            ]
            onPicked: value => root.tab = String(value)

            Binding on value {
                value: root.tab
            }
        }

        SettingGroup {
            objectName: "inspectorZoneGroup"
            width: parent.width
            visible: root._tab === "zone"

            SettingRow {
                text: qsTr("Name")

                TextField {
                    id: nameField

                    objectName: "zoneNameField"
                    width: 180
                    placeholderText: qsTr("No name")
                    maximumLength: root.editorController ? root.editorController.maxLayoutNameLength : 40
                    Accessible.name: qsTr("Name")
                    onActiveFocusChanged: {
                        if (activeFocus)
                            root._editingZoneId = root.zoneId;
                        else
                            root._editingZoneId = "";
                    }
                    onTextEdited: {
                        const targetId = root._editingZoneId !== "" ? root._editingZoneId : root.zoneId;
                        if (root._editingZoneId === "")
                            root._editingZoneId = targetId;
                        if (root.editorController && targetId !== "")
                            root.nameError = root.editorController.validateZoneName(targetId, text);
                    }
                    onEditingFinished: {
                        const targetId = root._editingZoneId !== "" ? root._editingZoneId : root.zoneId;
                        root._editingZoneId = activeFocus ? targetId : "";
                        if (!root.editorController || targetId === "")
                            return;
                        const err = root.editorController.validateZoneName(targetId, text);
                        if (targetId === root.zoneId)
                            root.nameError = err;
                        if (err === "")
                            root.editorController.updateZoneName(targetId, text);
                    }

                    Binding {
                        target: nameField
                        property: "text"
                        value: root.zone.name ?? ""
                        when: !nameField.activeFocus && root._editingZoneId === ""
                    }
                }
            }

            SettingRow {
                text: qsTr("Number")

                SpinBox {
                    id: numberSpin

                    objectName: "zoneNumberSpin"
                    from: 1
                    to: 99
                    Accessible.name: qsTr("Number")
                    onValueModified: {
                        if (!root.editorController || root.zoneId === "")
                            return;
                        const err = root.editorController.validateZoneNumber(root.zoneId, value);
                        root.numberError = err;
                        if (err === "")
                            root.editorController.updateZoneNumber(root.zoneId, value);
                        else
                            ++root._syncGen;
                    }

                    Binding on value {
                        value: root._syncGen >= 0 ? root.zoneNumber : root.zoneNumber
                    }
                }
            }

            SettingRow {
                text: qsTr("Unit")

                Segmented {
                    objectName: "zoneUnitSelector"
                    label: qsTr("Unit of the size")
                    options: [
                        {
                            "value": false,
                            "text": qsTr("Share")
                        },
                        {
                            "value": true,
                            "text": qsTr("Pixels")
                        }
                    ]
                    onPicked: val => {
                        if (root.editorController && root.zoneId !== "" && Boolean(val) !== root.fixed)
                            root.editorController.toggleZoneGeometryMode(root.zoneId);
                    }

                    Binding on value {
                        value: root.fixed
                    }
                }
            }

            SettingRow {
                text: qsTr("Position")

                Row {
                    spacing: Metrics.space6

                    SpinBox {
                        id: posXSpin

                        objectName: "zonePosXSpin"
                        from: 0
                        to: root.fixed ? Math.max(100, root.screenSize.width) : Math.max(0, 100 - root._geomW())
                        suffix: root.fixed ? "px" : "%"
                        Accessible.name: qsTr("Left")
                        onValueModified: root._commitGeometry(value, posYSpin.value, sizeWSpin.value, sizeHSpin.value)

                        Binding on value {
                            value: root._syncGen >= 0 ? root._geomX() : 0
                        }
                    }

                    SpinBox {
                        id: posYSpin

                        objectName: "zonePosYSpin"
                        from: 0
                        to: root.fixed ? Math.max(100, root.screenSize.height) : Math.max(0, 100 - root._geomH())
                        suffix: root.fixed ? "px" : "%"
                        Accessible.name: qsTr("Top")
                        onValueModified: root._commitGeometry(posXSpin.value, value, sizeWSpin.value, sizeHSpin.value)

                        Binding on value {
                            value: root._syncGen >= 0 ? root._geomY() : 0
                        }
                    }
                }
            }

            SettingRow {
                text: qsTr("Size")

                Row {
                    spacing: Metrics.space6

                    SpinBox {
                        id: sizeWSpin

                        objectName: "zoneSizeWSpin"
                        from: root.fixed ? root._minFixedZoneSize : Math.round(root._minZoneSize * 100)
                        to: root.fixed ? Math.max(100, root.screenSize.width) : 100
                        suffix: root.fixed ? "px" : "%"
                        Accessible.name: qsTr("Width")
                        onValueModified: root._commitGeometry(posXSpin.value, posYSpin.value, value, sizeHSpin.value)

                        Binding on value {
                            value: root._syncGen >= 0 ? root._geomW() : 25
                        }
                    }

                    SpinBox {
                        id: sizeHSpin

                        objectName: "zoneSizeHSpin"
                        from: root.fixed ? root._minFixedZoneSize : Math.round(root._minZoneSize * 100)
                        to: root.fixed ? Math.max(100, root.screenSize.height) : 100
                        suffix: root.fixed ? "px" : "%"
                        Accessible.name: qsTr("Height")
                        onValueModified: root._commitGeometry(posXSpin.value, posYSpin.value, sizeWSpin.value, value)

                        Binding on value {
                            value: root._syncGen >= 0 ? root._geomH() : 25
                        }
                    }
                }
            }

            SettingRow {
                text: qsTr("Overlay")

                Segmented {
                    objectName: "zoneOverlaySelector"
                    label: qsTr("Overlay of the zone")
                    options: [
                        {
                            "value": -1,
                            "text": qsTr("Layout")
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
                        if (root.editorController && root.zoneId !== "")
                            root.editorController.updateZoneAppearance(root.zoneId, "overlayDisplayMode", Number(val));
                    }

                    Binding on value {
                        value: root.zoneOverlayMode
                    }
                }
            }
        }

        InlineMessage {
            objectName: "inspectorValidationError"
            width: parent.width
            visible: root._tab === "zone" && (root.nameError !== "" || root.numberError !== "")
            kind: "error"
            text: root.nameError !== "" ? root.nameError : root.numberError
        }

        SettingGroup {
            objectName: "inspectorColorsGroup"
            width: parent.width
            visible: root._tab === "colors"

            SettingRow {
                text: qsTr("Own colors")

                Switch {
                    objectName: "ownColorsSwitch"
                    Accessible.name: qsTr("Own colors")
                    onToggled: {
                        if (root.editorController)
                            root.editorController.updateSelectedZonesAppearance("useCustomColors", checked);
                    }

                    Binding on checked {
                        value: root.ownColors
                    }
                }
            }

            SettingRow {
                visible: root.ownColors
                text: qsTr("Highlight")

                ColorButton {
                    id: highlightColorBtn

                    objectName: "highlightColorButton"
                    text: qsTr("Highlight")
                    picker: false
                    alpha: true
                    color: root.highlightColor
                    onClicked: root.picking = root.picking === 0 ? -1 : 0
                }
            }

            SettingRow {
                visible: root.ownColors
                text: qsTr("Inactive")

                ColorButton {
                    id: inactiveColorBtn

                    objectName: "inactiveColorButton"
                    text: qsTr("Inactive")
                    picker: false
                    alpha: true
                    color: root.inactiveColor
                    onClicked: root.picking = root.picking === 1 ? -1 : 1
                }
            }

            SettingRow {
                visible: root.ownColors
                text: qsTr("Border")

                ColorButton {
                    id: borderColorBtn

                    objectName: "borderColorButton"
                    text: qsTr("Border")
                    picker: false
                    alpha: true
                    color: root.borderColor
                    onClicked: root.picking = root.picking === 2 ? -1 : 2
                }
            }

            SettingRow {
                visible: root.ownColors
                text: qsTr("Opacity with a window")

                Slider {
                    id: activeOpacitySlider

                    objectName: "activeOpacitySlider"
                    implicitWidth: 120
                    from: 0
                    to: 100
                    stepSize: 1
                    suffix: "%"
                    Accessible.name: qsTr("Opacity with a window")
                    onMoved: {
                        if (root.editorController)
                            root.editorController.updateSelectedZonesAppearance("activeOpacity", Math.round(value) / 100);
                    }

                    Binding on value {
                        value: root.activeOpacityPct
                        when: !activeOpacitySlider.pressed
                    }
                }
            }

            SettingRow {
                visible: root.ownColors
                text: qsTr("Opacity with no window")

                Slider {
                    id: inactiveOpacitySlider

                    objectName: "inactiveOpacitySlider"
                    implicitWidth: 120
                    from: 0
                    to: 100
                    stepSize: 1
                    suffix: "%"
                    Accessible.name: qsTr("Opacity with no window")
                    onMoved: {
                        if (root.editorController)
                            root.editorController.updateSelectedZonesAppearance("inactiveOpacity", Math.round(value) / 100);
                    }

                    Binding on value {
                        value: root.inactiveOpacityPct
                        when: !inactiveOpacitySlider.pressed
                    }
                }
            }

            SettingRow {
                visible: root.ownColors
                text: qsTr("Border width")

                SpinBox {
                    objectName: "borderWidthSpin"
                    from: 0
                    to: root.editorController ? root.editorController.zoneBorderWidthMax : 64
                    suffix: "px"
                    Accessible.name: qsTr("Border width")
                    onValueModified: {
                        if (root.editorController)
                            root.editorController.updateSelectedZonesAppearance("borderWidth", value);
                        ++root._syncGen;
                    }

                    Binding on value {
                        value: root._syncGen >= 0 ? root.borderWidthVal : 2
                    }
                }
            }

            SettingRow {
                visible: root.ownColors
                text: qsTr("Corner radius")

                SpinBox {
                    objectName: "borderRadiusSpin"
                    from: 0
                    to: root.editorController ? root.editorController.zoneBorderRadiusMax : 64
                    suffix: "px"
                    Accessible.name: qsTr("Corner radius")
                    onValueModified: {
                        if (root.editorController)
                            root.editorController.updateSelectedZonesAppearance("borderRadius", value);
                        ++root._syncGen;
                    }

                    Binding on value {
                        value: root._syncGen >= 0 ? root.borderRadiusVal : 8
                    }
                }
            }
        }
    }
}
