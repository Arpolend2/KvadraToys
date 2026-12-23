import QtQuick 2.6
import Sailfish.Silica 1.0

ApplicationWindow {
    function openHints() {
        if (!pageStack.currentPage || pageStack.currentPage.objectName !== "hintsPage")
            pageStack.replace(hintsPageComponent, {}, PageStackAction.Immediate)
    }
    function openSearch() {
        if (pageStack.currentPage && pageStack.currentPage.objectName === "searchPage")
            pageStack.currentPage.focusSearch()
        else
            pageStack.replace(Qt.resolvedUrl("SearchPage.qml"), {}, PageStackAction.Immediate)
    }
    function focusCurrentSearch() {
        if (pageStack.currentPage && pageStack.currentPage.objectName === "searchPage")
            pageStack.currentPage.focusSearch()
    }
    allowedOrientations: Orientation.All
    cover: Qt.resolvedUrl("CoverPage.qml")
    initialPage: hintsPageComponent
    Component {
        id: hintsPageComponent
        Page {
            objectName: "hintsPage"
            allowedOrientations: Orientation.All

            Flickable {
                id: scroller
                objectName: "shortcutScroller"
                anchors.fill: parent
                contentHeight: content.height + Theme.paddingLarge
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Column {
                    id: content
                    width: scroller.width
                    spacing: Theme.paddingLarge

                    PageHeader { title: "Сочетания с клавишей Start" }

                    Grid {
                        id: shortcutGrid
                        objectName: "shortcutGrid"
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * Theme.horizontalPageMargin
                        columns: width >= 600 ? 2 : 1
                        columnSpacing: Theme.paddingLarge
                        rowSpacing: Theme.paddingMedium
                        opacity: inputGuard.locked ? 0.45 : 1.0
                        property real itemWidth: (width - (columns - 1) * columnSpacing) / columns

                        Repeater {
                            model: ListModel {
                                ListElement { key: "D"; action: "Открыть домашний экран" }
                                ListElement { key: "M"; action: "Открыть верхнее меню" }
                                ListElement { key: "N"; action: "Открыть события и уведомления" }
                                ListElement { key: "L"; action: "Открыть сетку приложений" }
                                ListElement { key: "PgDn"; action: "Свернуть текущее окно" }
                                ListElement { key: "S"; action: "Поиск в интернете и файлах" }
                            }
                            delegate: Item {
                                objectName: "shortcut-" + key
                                width: shortcutGrid.itemWidth
                                height: Math.max(keycap.height, actionLabel.implicitHeight)

                                Item {
                                    id: keycap
                                    width: Math.max(Theme.fontSizeSmall * 4.5, keyLabel.implicitWidth + Theme.paddingLarge)
                                    height: Theme.fontSizeSmall * 2.8
                                    anchors.verticalCenter: parent.verticalCenter

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: Theme.paddingMedium / 2
                                        color: Theme.highlightColor
                                        opacity: 0.25
                                    }
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: Theme.paddingMedium / 2
                                        color: "transparent"
                                        border.color: Theme.highlightColor
                                    }
                                    Label {
                                        id: keyLabel
                                        anchors.centerIn: parent
                                        text: key
                                        font.bold: true
                                        font.pixelSize: Theme.fontSizeSmall
                                    }
                                }
                                Label {
                                    id: actionLabel
                                    anchors.left: keycap.right
                                    anchors.leftMargin: Theme.paddingMedium
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    wrapMode: Text.Wrap
                                    text: action
                                }
                            }
                        }
                    }

                }
            }
        }
    }
}
