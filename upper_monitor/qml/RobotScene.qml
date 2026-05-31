import QtQuick
import QtQuick3D

Window {
    id: root

    width: 1280
    height: 720
    visible: true
    title: "Upper Monitor Digital Twin"
    color: "#222222"

    readonly property real millimetersToMeters: 0.001
    readonly property real wheelRadiusMeters: 0.05
    readonly property real bodyCenterXMillimeters: 164.09
    readonly property real bodyCenterZMillimeters: 156.76
    readonly property real wheelMeshCenterXMillimeters: 9.77
    readonly property real wheelMeshCenterYMillimeters: 32.39
    readonly property real wheelMeshCenterZMillimeters: 32.39
    property real wheelFlAngle: 0
    property real wheelFrAngle: 0
    property real wheelRlAngle: 0
    property real wheelRrAngle: 0

    function safeNumber(value, fallbackValue) {
        return typeof value === "number" && isFinite(value) ? value : fallbackValue
    }

    function sceneXInMillimeters() {
        if (typeof viewModel !== "undefined" && viewModel !== null) {
            return safeNumber(viewModel.posX, 0)
        }
        if (typeof telemetry !== "undefined" && telemetry !== null) {
            return safeNumber(telemetry.sceneX, 0)
        }
        return 0
    }

    function sceneZInMillimeters() {
        if (typeof viewModel !== "undefined" && viewModel !== null) {
            return -safeNumber(viewModel.posY, 0)
        }
        if (typeof telemetry !== "undefined" && telemetry !== null) {
            return safeNumber(telemetry.sceneZ, 0)
        }
        return 0
    }

    function safeYaw() {
        if (typeof viewModel !== "undefined" && viewModel !== null) {
            return safeNumber(viewModel.yaw, 0)
        }
        if (typeof telemetry !== "undefined" && telemetry !== null) {
            return safeNumber(telemetry.yaw, 0)
        }
        return 0
    }

    function hasViewModelWheelSpeeds() {
        if (typeof viewModel === "undefined" || viewModel === null) {
            return false
        }
        var speeds = viewModel.wheelSpeeds
        return speeds !== undefined && speeds !== null && speeds.length >= 4
    }

    function wheelSpeed(index) {
        if (!hasViewModelWheelSpeeds()) {
            return 0
        }
        return safeNumber(viewModel.wheelSpeeds[index], 0)
    }

    function telemetryWheelAngle(index) {
        if (typeof telemetry === "undefined" || telemetry === null) {
            return 0
        }

        switch (index) {
        case 0:
            return safeNumber(telemetry.wheelFlRotation, 0)
        case 1:
            return safeNumber(telemetry.wheelFrRotation, 0)
        case 2:
            return safeNumber(telemetry.wheelRlRotation, 0)
        case 3:
            return safeNumber(telemetry.wheelRrRotation, 0)
        default:
            return 0
        }
    }

    function wheelAngle(index) {
        if (!hasViewModelWheelSpeeds()) {
            return telemetryWheelAngle(index)
        }

        switch (index) {
        case 0:
            return wheelFlAngle
        case 1:
            return wheelFrAngle
        case 2:
            return wheelRlAngle
        case 3:
            return wheelRrAngle
        default:
            return 0
        }
    }

    Timer {
        interval: 16
        running: true
        repeat: true

        onTriggered: {
            if (!root.hasViewModelWheelSpeeds()) {
                return
            }

            var deltaTime = interval / 1000.0
            var degreesPerRadian = 180.0 / Math.PI
            var radius = Math.max(root.wheelRadiusMeters, 0.001)

            // 闈㈣瘯鑰冪偣: 椹卞姩绾ф暟瀛楀鐢?(Actuator-level Sync)锛氬皢搴曞眰鐢垫満缂栫爜鍣ㄥ弽棣堢殑杞€熺Н鍒嗕负 3D 杞瓙濮挎€併€?            root.wheelFlAngle = (root.wheelFlAngle + root.wheelSpeed(0) * deltaTime * degreesPerRadian / radius) % 360.0
            root.wheelFrAngle = (root.wheelFrAngle + root.wheelSpeed(1) * deltaTime * degreesPerRadian / radius) % 360.0
            root.wheelRlAngle = (root.wheelRlAngle + root.wheelSpeed(2) * deltaTime * degreesPerRadian / radius) % 360.0
            root.wheelRrAngle = (root.wheelRrAngle + root.wheelSpeed(3) * deltaTime * degreesPerRadian / radius) % 360.0
        }
    }

    View3D {
        anchors.fill: parent
        camera: sceneCamera

        environment: SceneEnvironment {
            clearColor: "#222222"
            backgroundMode: SceneEnvironment.Color
        }

        PerspectiveCamera {
            id: sceneCamera
            position: Qt.vector3d(robotRoot.x,
                                  root.safeNumber(0.25, 0.25),
                                  robotRoot.z + root.safeNumber(1.2, 1.2))
            eulerRotation.x: -12
            clipNear: 0.001
            clipFar: 10000
        }

        DirectionalLight {
            eulerRotation.x: -30
            eulerRotation.y: 30
            brightness: 2.0
            castsShadow: false
        }

        PointLight {
            position: Qt.vector3d(0, 1.0, 1.5)
            brightness: 80.0
            castsShadow: false
        }

        Node {
            id: robotRoot
            objectName: "robotRoot"

            // Interview Point: Coordinate Transformation - protocol X/Y maps to QtQuick 3D X/Z.
            x: root.safeNumber(root.sceneXInMillimeters(), 0) * root.safeNumber(root.millimetersToMeters, 0)
            y: root.safeNumber(0, 0)
            z: root.safeNumber(root.sceneZInMillimeters(), 0) * root.safeNumber(root.millimetersToMeters, 0)

            // Interview Point: Pose Binding - yaw only rotates robotRoot around its own origin.
            eulerRotation.y: root.safeYaw()
            // Interview Point: Unit Alignment - CAD mesh millimeters are converted to scene meters.
            scale: Qt.vector3d(root.safeNumber(0.001, 0.001),
                               root.safeNumber(0.001, 0.001),
                               root.safeNumber(0.001, 0.001))



            Node {
                id: visualModelOffsetNode
                objectName: "visualModelOffsetNode"

                // Interview Point: Pivot vs. Center - robotRoot remains the geometric center, child node compensates CAD origin.
                position: Qt.vector3d(-root.safeNumber(root.bodyCenterXMillimeters, 0),
                                      root.safeNumber(113.12, 0),
                                      -root.safeNumber(root.bodyCenterZMillimeters, 0))

                Model {
                    id: body
                source: "qrc:/UpperMonitor/qml/assets/models/robot_body.mesh"
                materials: PrincipledMaterial {
                    baseColor: "#444444"
                    metalness: 0.7
                    roughness: 0.3
                }
                // 闈㈣瘯鑰冪偣: QRC 璧勬簮鍔犺浇鐩戞帶 (Model.status)锛屽睍绀哄 Qt 璧勬簮绯荤粺鐨勬繁搴︽帉鎺с€?                Component.onCompleted: console.log("robot_body source:", source)

                }
            }

            Node {
                id: wheelFl
                position: Qt.vector3d(115.93, -108.58, -155.11)

                // 闈㈣瘯鑰冪偣: 鍙樻崲灞傜骇 (Transform Hierarchy)锛氱埗鑺傜偣鎺у埗鍏ㄥ眬浣嶅Э锛屽瓙鑺傜偣鎺у埗杞瓙灞€閮ㄨ嚜杞€?                eulerRotation.x: root.wheelAngle(0)

                Model {
                    source: "qrc:/UpperMonitor/qml/assets/models/mecanum_wheel.mesh"
                    position: Qt.vector3d(-root.wheelMeshCenterXMillimeters,
                                          -root.wheelMeshCenterYMillimeters,
                                          -root.wheelMeshCenterZMillimeters)
                    materials: PrincipledMaterial {
                        baseColor: "#444444"
                        metalness: 0.7
                        roughness: 0.3
                    }
                    Component.onCompleted: console.log("mecanum_wheel_fl source:", source)
                }
            }

            Node {
                id: wheelFr
                position: Qt.vector3d(115.93, -108.58, 155.11)
                eulerRotation.x: root.wheelAngle(1)

                Model {
                    source: "qrc:/UpperMonitor/qml/assets/models/mecanum_wheel.mesh"
                    position: Qt.vector3d(-root.wheelMeshCenterXMillimeters,
                                          -root.wheelMeshCenterYMillimeters,
                                          -root.wheelMeshCenterZMillimeters)
                    materials: PrincipledMaterial {
                        baseColor: "#444444"
                        metalness: 0.7
                        roughness: 0.3
                    }
                    Component.onCompleted: console.log("mecanum_wheel_fr source:", source)
                }
            }

            Node {
                id: wheelRl
                position: Qt.vector3d(-115.93, -108.58, -155.11)
                eulerRotation.x: root.wheelAngle(2)

                Model {
                    source: "qrc:/UpperMonitor/qml/assets/models/mecanum_wheel.mesh"
                    position: Qt.vector3d(-root.wheelMeshCenterXMillimeters,
                                          -root.wheelMeshCenterYMillimeters,
                                          -root.wheelMeshCenterZMillimeters)
                    materials: PrincipledMaterial {
                        baseColor: "#444444"
                        metalness: 0.7
                        roughness: 0.3
                    }
                    Component.onCompleted: console.log("mecanum_wheel_rl source:", source)
                }
            }

            Node {
                id: wheelRr
                position: Qt.vector3d(-115.93, -108.58, 155.11)
                eulerRotation.x: root.wheelAngle(3)

                Model {
                    source: "qrc:/UpperMonitor/qml/assets/models/mecanum_wheel.mesh"
                    position: Qt.vector3d(-root.wheelMeshCenterXMillimeters,
                                          -root.wheelMeshCenterYMillimeters,
                                          -root.wheelMeshCenterZMillimeters)
                    materials: PrincipledMaterial {
                        baseColor: "#444444"
                        metalness: 0.7
                        roughness: 0.3
                    }
                    Component.onCompleted: console.log("mecanum_wheel_rr source:", source)
                }
            }
        }
    }
}
