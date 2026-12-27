// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import Phosphor.Design

// Editable row of percentage preset chips matching 08-Editor 04-Template.qml.
// Shows each fraction in `values` as a Chip plus a "+" button to add a new stop.
Item {
    id: root

    property var values: []
    property int minPercent: 5
    property int maxPercent: 100
    property int maxCount: 16
    property real dedupeEpsilon: 0.01
    property string label: ""

    signal edited(var newValues)

    property bool _adding: false

    readonly property int count: values ? values.length : 0
    readonly property bool full: count >= maxCount

    function _hasDuplicate(percent: int): bool {
        const fraction = Math.max(minPercent, Math.min(maxPercent, percent)) / 100;
        const list = values || [];
        for (let i = 0; i < list.length; ++i) {
            if (Math.abs(Number(list[i]) - fraction) < dedupeEpsilon)
                return true;
        }
        return false;
    }

    function addPercent(percent: int) {
        if (full || _hasDuplicate(percent))
            return;
        const fraction = Math.max(minPercent, Math.min(maxPercent, percent)) / 100;
        const next = (values || []).slice();
        next.push(fraction);
        next.sort((a, b) => Number(a) - Number(b));
        edited(next);
    }

    function removeAt(index: int) {
        const list = values || [];
        if (index < 0 || index >= list.length)
            return;
        const next = list.slice();
        next.splice(index, 1);
        edited(next);
    }

    implicitWidth: Math.min(280, contentRow.implicitWidth)
    implicitHeight: contentRow.implicitHeight

    Flow {
        id: contentRow

        width: 280
        spacing: Metrics.space6

        Repeater {
            model: root.values ?? []

            Item {
                id: chipItem

                required property real modelData
                required property int index

                implicitWidth: chipRect.implicitWidth + (removeBtn.visible ? removeBtn.width - Metrics.space4 : 0)
                implicitHeight: Math.max(chipRect.implicitHeight, Metrics.controlHeight)

                Chip {
                    id: chipRect

                    anchors.verticalCenter: parent.verticalCenter
                    text: Math.round(chipItem.modelData * 100) + "%"
                    hovered: chipHover.hovered
                }

                IconButton {
                    id: removeBtn

                    objectName: "removePreset_" + chipItem.index
                    anchors.left: chipRect.right
                    anchors.leftMargin: -Metrics.space4
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.enabled
                    iconName: "close"
                    text: qsTr("Remove %1% from %2").arg(Math.round(chipItem.modelData * 100)).arg(root.label)
                    onClicked: {
                        const idx = chipItem.index;
                        Qt.callLater(() => root.removeAt(idx));
                    }
                }

                HoverHandler {
                    id: chipHover
                }
            }
        }

        Row {
            visible: root._adding
            spacing: Metrics.space4

            SpinBox {
                id: addSpin

                objectName: "addPresetSpin"
                anchors.verticalCenter: parent.verticalCenter
                from: root.minPercent
                to: root.maxPercent
                value: 50
                suffix: "%"
                Accessible.name: qsTr("New preset percentage for %1").arg(root.label)
            }

            IconButton {
                objectName: "confirmAddPresetButton"
                anchors.verticalCenter: parent.verticalCenter
                iconName: "check"
                text: qsTr("Confirm preset for %1").arg(root.label)
                enabled: !root.full && !root._hasDuplicate(addSpin.value)
                onClicked: {
                    root.addPercent(addSpin.value);
                    root._adding = false;
                }
            }

            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                iconName: "close"
                text: qsTr("Cancel adding preset")
                onClicked: root._adding = false
            }
        }

        IconButton {
            objectName: "openAddPresetButton"
            visible: !root._adding
            enabled: root.enabled && !root.full
            iconName: "plus"
            text: qsTr("Add a size to %1").arg(root.label)
            onClicked: root._adding = true
        }
    }
}
