import QtQuick 2.15
import QtQuick.Window 2.15
import QtQuick.Layouts 1.15

Window {
    id: mainWindow
    visible: true
    width: 320
    height: 320
    title: "GridLayout图片拖动示例"

    // 定义网格属性
    property int gridSize: 3
    property int cellSize: 100
    property int spacing: 10
    property bool dragActive: false
    // property color currentRectColor: "red"
    Rectangle {
        id: rect_move
        x: 50
        y: 50
        width: cellSize
        height: cellSize
        color: "blue"
        radius: 10
        border.color: "white"
        border.width: 2
        visible: false
        z:1

        Drag.active: dragActive
        Drag.hotSpot.x: 10
        Drag.hotSpot.y: 10

        // 鼠标区域用于检测拖拽
        MouseArea {
            id:dragArea
            anchors.fill: parent
            drag.target: parent
        }
    }

    GridLayout {
        id: gridLayout
        anchors.centerIn: parent
        columns: gridSize
        //spacing: spacing
        width: gridSize * cellSize + (gridSize - 1) * spacing
        height: gridSize * cellSize + (gridSize - 1) * spacing

        // 创建可拖动的图片项
        Repeater {
            model: 9
            Rectangle {
                id: rect_origin
                width: cellSize
                height: cellSize
                color: index%2 ? "red" : "blue"

                property color currentRectColor: "red"

                DropArea {
                    anchors.fill: parent
                    onDropped: {
                        if (index > 6) {
                            parent.color = drop.source.color
                            console.log("drop color" + drop.source.color)
                        }
                    }
                    onEntered: {
                        if (index > 6) {
                            currentRectColor = parent.color
                            parent.color = "gray"
                        }
                    }
                    onExited: {
                        if (index > 6) {
                            parent.color = currentRectColor
                        }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    drag.target: index <= 6 ? rect_move :null

                    onPressed: {
                        if (index <= 6) {
                            rect_move.color = parent.color
                            rect_move.x = parent.x + 2
                            rect_move.y = parent.y + 2
                            rect_move.visible = true
                            dragActive = true
                            rect_move.z = 10
                        }
                    }

                    onReleased: {
                        if (index <= 6) {
                            rect_move.Drag.drop()
                            rect_move.visible = false
                            dragActive = false
                        }
                    }

                    onDoubleClicked: {
                        if (index <= 6) {
                            console.log("current index: " + index)
                        }
                    }
                }
            }
        }
    }
}
