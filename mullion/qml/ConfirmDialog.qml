// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import Phosphor.Design

// Unsaved-changes confirmation dialog matching 08-Editor 03-States.qml.
Scrim {
    id: root

    property string layoutName: ""
    property string nextAction: ""
    property bool canSave: true

    signal saveRequested
    signal discardRequested
    signal cancelled

    anchors.fill: parent
    dismissOnClick: false
    dismissOnEscape: true
    accessibleName: qsTr("Unsaved changes")

    onDismissed: root.cancelled()
    onShownChanged: {
        if (shown)
            Qt.callLater(() => card.forceActiveFocus());
    }

    DialogCard {
        id: card

        objectName: "confirmDialogCard"
        anchors.centerIn: parent
        width: 420
        title: root.layoutName.trim() !== "" ? qsTr("Save the changes to %1?").arg(root.layoutName.trim()) : qsTr("Save the changes?")
        acceptText: root.canSave ? qsTr("Save") : ""
        rejectText: qsTr("Cancel")
        extraText: qsTr("Discard")

        onAccepted: root.saveRequested()
        onRejected: root.cancelled()
        onExtraClicked: root.discardRequested()

        Text {
            objectName: "confirmNextText"
            width: parent.width
            visible: root.nextAction !== ""
            wrapMode: Text.WordWrap
            text: root.nextAction
            textFormat: Text.PlainText
            color: Theme.muted
            font.family: Metrics.fontUi
            font.pixelSize: Metrics.textBody
            font.weight: Metrics.weightBody
        }
    }
}
