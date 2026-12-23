import QtQuick 2.6

Item {
    id: root
    property int allowedOrientations
    property url cover
    property Component initialPage
    property QtObject pageStack: QtObject {
        property Item currentPage: loader.item
        property int depth: loader.item ? 1 : 0
        property int lastOperation: -1
        function replace(page, properties, action) {
            lastOperation = action
            loader.sourceComponent = undefined
            loader.source = ""
            if (typeof page === "string")
                loader.source = page
            else
                loader.sourceComponent = page
        }
    }
    width: 360
    height: 640
    Loader {
        id: loader
        anchors.fill: parent
        sourceComponent: root.initialPage
    }
}
