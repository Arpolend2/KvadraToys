import QtQuick 2.6
import Sailfish.Silica 1.0
import Nemo.Thumbnailer 1.0

Page {
    objectName: "searchPage"
    allowedOrientations: Orientation.All
    function focusSearch() {
        results.positionViewAtBeginning()
        query.forceActiveFocus()
    }

    Column {
        id: searchControls
        anchors.top: parent.top
        width: parent.width
        PageHeader { title: "Поиск" }
        TextField {
            id: query
            objectName: "searchQuery"
            width: parent.width
            placeholderText: "Название файла или запрос"
            onTextChanged: {
                fileSearch.search("")
                fileSearch.suggest("")
                debounce.restart()
            }
            Keys.onReturnPressed: {
                fileSearch.searchWeb(text)
                event.accepted = true
            }
        }
    }

    SilicaListView {
        id: results
        objectName: "searchResults"
        anchors.top: searchControls.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        clip: true
        model: fileSearch
        currentIndex: -1
        header: Column {
            id: controls
            width: results.width
            spacing: Theme.paddingMedium
            Repeater {
                model: fileSearch.suggestions
                delegate: BackgroundItem {
                    objectName: "webSuggestion"
                    width: controls.width
                    height: Math.max(suggestion.implicitHeight, webIcon.height) + 2 * Theme.paddingMedium
                    onClicked: fileSearch.searchWeb(modelData)
                    Image {
                        id: webIcon
                        x: Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.iconSizeMedium
                        height: width
                        source: "image://theme/icon-m-search"
                    }
                    Label {
                        id: suggestion
                        x: webIcon.x + webIcon.width + Theme.paddingMedium
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - x - Theme.horizontalPageMargin
                        font.pixelSize: Theme.fontSizeSmall
                        text: modelData
                        elide: Text.ElideRight
                    }
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.Wrap
                text: fileSearch.suggestionError
                visible: text.length > 0
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.Wrap
                text: fileSearch.status
                visible: text.length > 0
            }
        }
        delegate: BackgroundItem {
            width: results.width
            height: Math.max(names.height, fileImage.height) + 2 * Theme.paddingMedium
            onClicked: fileSearch.openFile(index)
            Item {
                id: fileImage
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.iconSizeMedium
                height: width
                Image {
                    objectName: "fileTypeIcon"
                    anchors.fill: parent
                    source: fileIcon
                    visible: preview.status !== Thumbnail.Ready
                    fillMode: Image.PreserveAspectFit
                }
                Thumbnail {
                    id: preview
                    objectName: "filePreview"
                    anchors.fill: parent
                    source: filePreviewSource
                    mimeType: fileMimeType
                    sourceSize.width: width
                    sourceSize.height: height
                    visible: status === Thumbnail.Ready
                    fillMode: Thumbnail.PreserveAspectCrop
                }
            }
            Column {
                id: names
                x: fileImage.x + fileImage.width + Theme.paddingMedium
                y: Theme.paddingMedium
                width: parent.width - x - Theme.horizontalPageMargin
                Label {
                    width: parent.width
                    text: fileName
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    text: filePath
                    font.pixelSize: Theme.fontSizeSmall
                    truncationMode: TruncationMode.Fade
                }
            }
        }
        VerticalScrollDecorator {}
    }
    Timer {
        id: debounce
        interval: 300
        onTriggered: {
            fileSearch.search(query.text)
            fileSearch.suggest(query.text)
        }
    }
    Component.onCompleted: focusSearch()
    onStatusChanged: {
        if (status === PageStatus.Active)
            focusSearch()
    }
    Component.onDestruction: {
        if (fileSearch) {
            fileSearch.suggest("")
            fileSearch.search("")
        }
    }
}
