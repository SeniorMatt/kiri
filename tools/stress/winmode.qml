// A test window with odd behaviour, chosen by the last argument: minw big fixed splash tool selfresize retitle grow shrinkmin
import QtQuick
import QtQuick.Window
Window {
    id: w
    property string mode: Qt.application.arguments[Qt.application.arguments.length - 1]
    visible: true; width: 600; height: 500; color: "#335577"; title: "mode-" + mode
    Component.onCompleted: {
        if (mode === "minw") { minimumWidth = 1500; minimumHeight = 400; width = 1500 }
        if (mode === "big") { width = 3000; height = 1700 }
        if (mode === "fixed") { minimumWidth = maximumWidth = 500; minimumHeight = maximumHeight = 400; width = 500; height = 400 }
        if (mode === "splash") { flags = Qt.SplashScreen | Qt.WindowStaysOnTopHint; width = 400; height = 300 }
        if (mode === "tool") { flags = Qt.Tool; width = 300; height = 200 }
        if (mode === "tiny") { width = 120; height = 80 }
        if (mode === "tall") { width = 400; height = 2000 }
    }
    Timer { interval: 2000; running: w.mode === "selfresize" || w.mode === "retitle" || w.mode === "grow"
        onTriggered: {
            if (w.mode === "selfresize") { w.width = 700; w.height = 300 }
            if (w.mode === "retitle") { w.title = "renamed" }
            if (w.mode === "grow") { w.minimumWidth = 1400; w.width = 1400 }
        } }
    Window {
        id: kid
        transientParent: w
        visible: false; width: 420; height: 260; color: "#775533"; title: "child-" + w.mode
        modality: w.mode === "modalchild" ? Qt.WindowModal : Qt.NonModal
        flags: w.mode === "bigchild" ? Qt.Dialog : Qt.Dialog
        Component.onCompleted: { if (w.mode === "bigchild") { width = 1800; height = 1000 } }
    }
    Timer { interval: 1500; running: w.mode.indexOf("child") >= 0; onTriggered: kid.visible = true }
    Timer { interval: 6000; running: w.mode.indexOf("child") >= 0; onTriggered: kid.visible = false }
    Rectangle { anchors.centerIn: parent; width: 100; height: 100; radius: 50; color: "orange" }
}
