import QtQuick 2.6
import Sailfish.Silica 1.0

CoverBackground {
    Column {
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            margins: Theme.paddingLarge
        }
        spacing: Theme.paddingMedium

        Label {
            objectName: "coverShortcut"
            width: parent.width
            font.pixelSize: Math.round(Theme.fontSizeSmall * 0.9)
            wrapMode: Text.Wrap
            text: inputGuard.portrait ? "Портретный режим: блокировка ввода"
                 : inputGuard.locked && !inputGuard.deviceLocked
                   ? "Блокировка включена; устройство недоступно"
                 : inputGuard.locked ? "Клавиатура и тачпад заблокированы"
                 : "Q+W+E+R — переключить блокировку"
        }

    }

    CoverActionList {
        objectName: "coverActions"
        enabled: !inputGuard.portrait
        iconBackground: true
        CoverAction {
            objectName: "coverToggle"
            iconSource: Qt.resolvedUrl("icons/input-"
                                      + (inputGuard.locked ? "disabled-" : "enabled-")
                                      + (Theme.colorScheme === Theme.LightOnDark ? "white.svg" : "black.svg"))
            onTriggered: inputGuard.toggle = !inputGuard.toggle
        }
    }
}
