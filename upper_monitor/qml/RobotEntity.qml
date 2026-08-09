import QtQuick
import QtQuick3D

Node {
    id: root
    required property int robotId
    required property bool online
    required property real sceneX
    required property real sceneZ
    required property real yaw
    required property real wheelFl
    required property real wheelFr
    required property real wheelRl
    required property real wheelRr

    objectName: "robot-" + robotId
    visible: online
    position: Qt.vector3d(sceneX, 0, sceneZ)
    eulerRotation.y: yaw
    scale: Qt.vector3d(0.001, 0.001, 0.001)

    Model {
        source: "qrc:/UpperMonitor/qml/assets/models/robot_body.mesh"
        position: Qt.vector3d(-19.055, 113.12, -0.055)
        materials: PrincipledMaterial { baseColor: "#444444"; metalness: 0.7; roughness: 0.3 }
    }

    Repeater3D {
        model: [
            { px: 115.93, pz: -155.11, speed: root.wheelFl },
            { px: 115.93, pz: 155.11, speed: root.wheelFr },
            { px: -115.93, pz: -155.11, speed: root.wheelRl },
            { px: -115.93, pz: 155.11, speed: root.wheelRr }
        ]
        delegate: Node {
            required property var modelData
            position: Qt.vector3d(modelData.px, -108.58, modelData.pz)
            eulerRotation.x: modelData.speed * 10
            Model {
                source: "qrc:/UpperMonitor/qml/assets/models/mecanum_wheel.mesh"
                position: Qt.vector3d(-0.005, 30.26, -1.955)
                materials: PrincipledMaterial { baseColor: "#444444"; metalness: 0.7; roughness: 0.3 }
            }
        }
    }
}
