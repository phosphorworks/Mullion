// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Phosphor.Design

// Floating action pill bar on a selected zone or strip column, matching 08-Editor ZoneTools.qml.
// An entry of `tools` is { id, icon, text, enabled } or { line: true }.
Rectangle {
    id: root

    property var tools: []
    property int count: 1
    property string current: ""

    signal picked(string id)

    implicitWidth: row.width + 2 * Metrics.space8
    implicitHeight: Metrics.controlHeight + 2 * Metrics.space4
    radius: height / 2
    color: Theme.surface
    border.width: Metrics.lineWidth
    border.color: Theme.line

    // Keep clicks between tool icons inside the pill.
    TapHandler {
        gesturePolicy: TapHandler.WithinBounds
    }

    Row {
        id: row

        anchors.centerIn: parent
        spacing: Metrics.space2

        Text {
            objectName: "selectionCountBadge"
            anchors.verticalCenter: parent.verticalCenter
            visible: root.count > 1
            leftPadding: Metrics.space6
            rightPadding: Metrics.space6
            text: String(root.count)
            textFormat: Text.PlainText
            color: Theme.accent
            font.family: Metrics.fontMono
            font.pixelSize: Metrics.textBody
            font.weight: Metrics.weightStrongMono
        }

        Repeater {
            model: root.tools

            Item {
                id: tool

                required property var modelData
                readonly property bool isLine: modelData.line === true
                readonly property bool isEnabled: modelData.enabled !== false

                anchors.verticalCenter: parent.verticalCenter
                width: isLine ? Metrics.space8 : button.width
                height: Metrics.controlHeight

                Rectangle {
                    anchors.centerIn: parent
                    visible: tool.isLine
                    width: Metrics.lineWidth
                    height: Metrics.space16
                    color: Theme.line
                }

                IconButton {
                    id: button

                    objectName: "zoneTool_" + (tool.modelData.id ?? "")
                    visible: !tool.isLine
                    enabled: tool.isEnabled
                    iconName: tool.modelData.icon ?? ""
                    text: tool.modelData.text ?? ""
                    color: root.current === tool.modelData.id ? Theme.accent : (hovered || down ? Theme.text : Theme.muted)
                    onClicked: root.picked(tool.modelData.id)
                }
            }
        }
    }
}
