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

    function wheelX(index) { return index < 2 ? 115.93 : -115.93 }
    function wheelZ(index) { return index % 2 === 0 ? -155.11 : 155.11 }
    function wheelSpeed(index) {
        if (index === 0) return wheelFl
        if (index === 1) return wheelFr
        if (index === 2) return wheelRl
        return wheelRr
    }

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
        model: 4
        delegate: Node {
            required property int index
            position: Qt.vector3d(root.wheelX(index), -108.58, root.wheelZ(index))
            eulerRotation.x: root.wheelSpeed(index) * 10
            Model {
                source: "qrc:/UpperMonitor/qml/assets/models/mecanum_wheel.mesh"
                position: Qt.vector3d(-0.005, 30.26, -1.955)
                materials: PrincipledMaterial { baseColor: "#444444"; metalness: 0.7; roughness: 0.3 }
            }
        }
    }
}
