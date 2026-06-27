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

    function alarmColor(level) {
        if (level === "CRITICAL" || level === "ERROR" || level === "FATAL") {
            return "#e74c3c"
        }
        if (level === "WARN") {
            return "#f39c12"
        }
        return "#3498db"
    }

    function summaryNumber(value, digits, suffix) {
        if (typeof value !== "number" || !isFinite(value)) {
            return "--"
        }
        return value.toFixed(digits) + suffix
    }

    function recentLogRows() {
        if (!logCenter || !logCenter.recentLogs) {
            return []
        }

        var logs = logCenter.recentLogs
        return logs.slice(Math.max(0, logs.length - 5))
    }

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 16
        width: 220
        height: 72
        color: "#88000000"
        radius: 6
        border.color: statusIndicator.color
        border.width: 1

        Column {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 6

            Row {
                spacing: 8

                Rectangle {
                    id: statusIndicator
                    width: 10
                    height: 10
                    radius: 5
                    color: statusMonitor && statusMonitor.deviceOnline ? "#2ecc71"
                                                                      : (statusMonitor && statusMonitor.clientConnected ? "#f39c12" : "#e74c3c")
                }

                Text {
                    text: telemetry && telemetry.connectionStatus ? telemetry.connectionStatus : "等待连接"
                    color: "#f5f5f5"
                    font.pixelSize: 18
                }
            }

            Text {
                text: statusMonitor && statusMonitor.lastPacketAgeMs >= 0
                      ? "最近报文: " + statusMonitor.lastPacketAgeMs + " ms"
                      : "最近报文: --"
                color: "#d0d0d0"
                font.pixelSize: 14
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.topMargin: 104
        anchors.leftMargin: 16
        width: 260
        height: 264
        color: "#88000000"
        radius: 6
        border.color: "#666666"
        border.width: 1

        Column {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            Text {
                text: "统计"
                color: "#f5f5f5"
                font.pixelSize: 16
                font.bold: true
            }

            Grid {
                columns: 2
                rowSpacing: 6
                columnSpacing: 16

                Text { text: "接收帧"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: networkStats ? networkStats.receivedFrameCount : 0; color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "丢弃帧"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: networkStats ? networkStats.droppedFrameCount : 0; color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "CRC错误"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: networkStats ? networkStats.crcErrorCount : 0; color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "重同步"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: networkStats ? networkStats.resyncCount : 0; color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "吞吐量"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: telemetryStats ? telemetryStats.throughputFps.toFixed(1) + " fps" : "0.0 fps"; color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "错误率"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: telemetryStats ? telemetryStats.errorRatePercent.toFixed(1) + "%" : "0.0%"; color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "CRC错误率"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: telemetryStats ? telemetryStats.crcErrorRatePercent.toFixed(1) + "%" : "0.0%"; color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "队列长度"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: telemetryStats ? telemetryStats.queueLength : (telemetry ? telemetry.pendingPacketCount : 0); color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "最大队列"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: telemetryStats ? telemetryStats.maxQueueLength : 0; color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "UI间隔"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: telemetry ? telemetry.packetConsumeIntervalMs + " ms" : "0 ms"; color: "#ffffff"; font.pixelSize: 13 }
                Text { text: "统计间隔"; color: "#d0d0d0"; font.pixelSize: 13 }
                Text { text: telemetryStats ? telemetryStats.statsUpdateIntervalMs + " ms" : "0 ms"; color: "#ffffff"; font.pixelSize: 13 }
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.topMargin: 384
        anchors.leftMargin: 16
        width: 300
        height: 236
        color: "#88000000"
        radius: 6
        border.color: alarmCenter && alarmCenter.activeAlarmCount > 0
                      ? root.alarmColor(alarmCenter.activeAlarms[0].level)
                      : "#666666"
        border.width: 1

        Column {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            Row {
                spacing: 8

                Text {
                    text: "告警中心"
                    color: "#f5f5f5"
                    font.pixelSize: 16
                    font.bold: true
                }

                Text {
                    text: alarmCenter ? alarmCenter.activeAlarmCount : 0
                    color: alarmCenter && alarmCenter.activeAlarmCount > 0 ? "#ffffff" : "#d0d0d0"
                    font.pixelSize: 16
                    font.bold: true
                }
            }

            Text {
                visible: !alarmCenter || alarmCenter.activeAlarmCount === 0
                text: "当前无活动告警"
                color: "#d0d0d0"
                font.pixelSize: 13
            }

            Repeater {
                model: alarmCenter ? alarmCenter.activeAlarms : []

                Row {
                    width: parent ? parent.width : 0
                    spacing: 8

                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: root.alarmColor(modelData.level)
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Column {
                        width: parent.width - 16
                        spacing: 2

                        Text {
                            text: modelData.level + " / " + modelData.code
                            color: root.alarmColor(modelData.level)
                            font.pixelSize: 12
                            elide: Text.ElideRight
                            width: parent.width
                        }

                        Text {
                            text: modelData.message
                            color: "#ffffff"
                            font.pixelSize: 13
                            elide: Text.ElideRight
                            width: parent.width
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        width: 360
        height: 176
        color: "#88000000"
        radius: 6
        border.color: "#666666"
        border.width: 1

        Column {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            Text {
                text: "历史摘要"
                color: "#f5f5f5"
                font.pixelSize: 16
                font.bold: true
            }

            Column {
                spacing: 6

                Row {
                    spacing: 12

                    Text { text: "窗口"; color: "#d0d0d0"; font.pixelSize: 12; width: 40 }
                    Text { text: "包/s"; color: "#d0d0d0"; font.pixelSize: 12; width: 44 }
                    Text { text: "错误率"; color: "#d0d0d0"; font.pixelSize: 12; width: 54 }
                    Text { text: "CRC率"; color: "#d0d0d0"; font.pixelSize: 12; width: 54 }
                    Text { text: "最大队列"; color: "#d0d0d0"; font.pixelSize: 12; width: 50 }
                }

                Repeater {
                    model: telemetryHistory ? telemetryHistory.statsSummaries : []

                    Row {
                        spacing: 12

                        Text {
                            text: modelData.windowMinutes + "m"
                            color: "#ffffff"
                            font.pixelSize: 12
                            width: 40
                        }

                        Text {
                            text: modelData.valid ? root.summaryNumber(modelData.avgPacketsPerSecond, 1, "") : "--"
                            color: "#ffffff"
                            font.pixelSize: 12
                            width: 44
                        }

                        Text {
                            text: modelData.valid ? root.summaryNumber(modelData.avgErrorRatePercent, 1, "%") : "--"
                            color: "#ffffff"
                            font.pixelSize: 12
                            width: 54
                        }

                        Text {
                            text: modelData.valid ? root.summaryNumber(modelData.avgCrcErrorRatePercent, 1, "%") : "--"
                            color: "#ffffff"
                            font.pixelSize: 12
                            width: 54
                        }

                        Text {
                            text: modelData.valid ? modelData.maxQueueLength : "--"
                            color: "#ffffff"
                            font.pixelSize: 12
                            width: 50
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 208
        anchors.rightMargin: 16
        width: 360
        height: 248
        color: "#88000000"
        radius: 6
        border.color: logCenter && logCenter.recentLogCount > 0 ? "#e74c3c" : "#666666"
        border.width: 1

        Column {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            Row {
                spacing: 8

                Text {
                    text: "日志中心"
                    color: "#f5f5f5"
                    font.pixelSize: 16
                    font.bold: true
                }

                Text {
                    text: logCenter ? logCenter.recentLogCount : 0
                    color: logCenter && logCenter.recentLogCount > 0 ? "#ffffff" : "#d0d0d0"
                    font.pixelSize: 16
                    font.bold: true
                }
            }

            Text {
                visible: !logCenter || logCenter.recentLogCount === 0
                text: "暂无 WARN/ERROR 日志"
                color: "#d0d0d0"
                font.pixelSize: 13
            }

            Repeater {
                model: root.recentLogRows()

                Column {
                    width: parent ? parent.width : 0
                    spacing: 2

                    Text {
                        text: modelData.timestamp + " / " + modelData.level
                        color: root.alarmColor(modelData.level)
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        width: parent.width
                    }

                    Text {
                        text: modelData.message
                        color: "#ffffff"
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        width: parent.width
                    }
                }
            }
        }
    }
}
