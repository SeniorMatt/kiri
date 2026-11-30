import QtQuick
import QtQuick.Layouts
import QtCore as QC
import org.kde.kwin
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PlasmaComponents3
import org.kde.plasma.extras as PlasmaExtras
import org.kde.kirigami as Kirigami

// The hotkey overlay (niri's "Important Hotkeys"), drawn as a Plasma popup. A Qt.Popup window is the only kind of
// window drawn by a KWin script that gets the keyboard (KWin's popup grab), and KWin closes it on a click outside;
// the active window stays the same, so the focus is back where it was when it closes.
Item {
    id: overlay

    // set by main.qml: HotkeyOverlay from main.js, a function that reads the lists, and what Enter on a Kiri action does
    property var hotkeys: null
    property var loadModel: null
    signal openAction(string name)
    // an action of another component: System Settings' Shortcuts page on that component
    signal openShortcuts(string component)

    property var model: ({ important: [], all: [] })
    property bool showAll: false
    property string query: searchField.text
    // the sections on screen, spread over columns; `flat` is every entry shown, in keyboard order
    property var view: []
    property var flat: []
    property int currentIndex: -1
    property bool closing: false

    readonly property int columnWidth: Kirigami.Units.gridUnit * 19
    property bool hovering: false
    // where the pointer was when the overlay opened: the row that happens to appear under it is not picked
    property point openCursor: Qt.point(-1, -1)
    readonly property int rowHeight: Math.round(Kirigami.Units.gridUnit * 1.45)
    // the screen it opens on, set when it opens (KWin does not say when the active screen changes)
    property rect screenRect: Qt.rect(0, 0, 1280, 720)
    readonly property int columnCount: Math.max(1, Math.min(3, Math.floor((screenRect.width * 0.9 - Kirigami.Units.gridUnit * 4) / (columnWidth + Kirigami.Units.gridUnit))))

    // the first start and the "Show at startup" box (see HotkeyOverlay.showNow); a file of Kiri's own, as QSettings
    // would rewrite all of kwinrc
    QC.Settings {
        id: store
        category: "HotkeyOverlay"
        location: QC.StandardPaths.writableLocation(QC.StandardPaths.GenericConfigLocation) + "/kirirc"
        property bool shown: false
        property string showAtStartup: ""
        property string settingWas: ""
    }
    property bool skipSetting: true

    function startupState() {
        return { shown: store.shown, override: store.showAtStartup, base: store.settingWas };
    }

    function showAtStartupIfWanted(skip) {
        skipSetting = skip;
        if (hotkeys.showNow(skip, startupState())) {
            open();
        }
    }

    function toggle() {
        if (dialog.visible && !closing) {
            close();
        } else {
            open();
        }
    }

    function open() {
        if (loadModel === null) {
            return;
        }
        if (Workspace.activeScreen) {
            screenRect = Workspace.activeScreen.geometry;
        }
        loadModel((model) => {
            overlay.model = model;
            overlay.showAll = false;
            searchField.text = "";
            overlay.currentIndex = -1;
            overlay.openCursor = Workspace.cursorPos;
            overlay.rebuild();
            overlay.closing = false;
            startupBox.checked = overlay.hotkeys.showAtStartup(overlay.skipSetting, overlay.startupState());
            if (!store.shown) {
                store.shown = true;
                store.sync();
            }
            dialog.opacity = 0;
            content.scale = 0.96;
            dialog.visible = true;
            overlay.place();
            content.forceActiveFocus();
            showAnimation.restart();
        });
    }

    function close() {
        if (!dialog.visible) {
            return;
        }
        closing = true;
        hideAnimation.restart();
    }

    function rebuild() {
        if (hotkeys === null) {
            return;
        }
        const sections = hotkeys.filter(showAll ? model.all : model.important, query);
        const columns = hotkeys.columns(sections, columnCount);
        const flatList = [];
        const result = columns.map((column, c) => {
            let row = 0;
            return column.map(section => {
                row += 1.5;
                return {
                    title: section.title,
                    entries: section.entries.map(entry => {
                        const item = { entry: entry, index: flatList.length, column: c, row: row++ };
                        flatList.push(item);
                        return item;
                    }),
                };
            });
        });
        flat = flatList;
        view = result;
        if (currentIndex >= flat.length) {
            currentIndex = flat.length - 1;
        }
        if (query !== "" && currentIndex < 0 && flat.length > 0) {
            currentIndex = 0;
        }
        Qt.callLater(place);
    }

    // the list is built again once typing pauses: building it takes a while with every shortcut shown, and doing
    // that for each key made KWin drop keys typed quickly
    onQueryChanged: filterTimer.restart()
    Timer {
        id: filterTimer
        interval: 80
        onTriggered: {
            overlay.currentIndex = overlay.query === "" ? -1 : 0;
            overlay.rebuild();
        }
    }
    onShowAllChanged: {
        currentIndex = -1;
        flick.contentY = 0;
        rebuild();
    }
    onColumnCountChanged: rebuild()

    // centered on the screen with the focus (KWin's active output: the one of the pointer or of the focused window,
    // as Plasma's settings say)
    function place() {
        const area = screenRect;
        dialog.x = Math.round(area.x + (area.width - dialog.width) / 2);
        dialog.y = Math.round(area.y + (area.height - dialog.height) / 2);
    }

    function move(step) {
        if (flat.length === 0) {
            return;
        }
        currentIndex = currentIndex < 0 ? (step > 0 ? 0 : flat.length - 1) : Math.max(0, Math.min(flat.length - 1, currentIndex + step));
    }

    // Left/Right: the entry of the next column that is nearest in height
    function moveColumn(step) {
        if (flat.length === 0) {
            return;
        }
        if (currentIndex < 0) {
            currentIndex = 0;
            return;
        }
        const from = flat[currentIndex];
        let best = -1;
        for (const item of flat) {
            if (item.column === from.column + step && (best < 0 || Math.abs(item.row - from.row) < Math.abs(flat[best].row - from.row))) {
                best = item.index;
            }
        }
        if (best >= 0) {
            currentIndex = best;
        }
    }

    function activate(index) {
        const item = flat[index];
        if (item === undefined) {
            return;
        }
        if (item.entry.kiri) {
            openAction(item.entry.id);
        } else {
            openShortcuts(item.entry.component);
        }
        close();
    }

    // keys of the overlay (with or without the search line): the rest goes into the search line
    function handleKey(event) {
        switch (event.key) {
        case Qt.Key_Escape:
            if (searchField.text !== "") {
                searchField.text = "";
            } else {
                close();
            }
            event.accepted = true;
            return;
        case Qt.Key_Up:
            move(-1);
            event.accepted = true;
            return;
        case Qt.Key_Down:
            move(1);
            event.accepted = true;
            return;
        case Qt.Key_Left:
        case Qt.Key_Right:
            if (searchField.activeFocus && event.modifiers !== Qt.NoModifier) {
                return;
            }
            moveColumn(event.key === Qt.Key_Left ? -1 : 1);
            event.accepted = true;
            return;
        case Qt.Key_PageUp:
        case Qt.Key_PageDown:
            move(event.key === Qt.Key_PageUp ? -10 : 10);
            event.accepted = true;
            return;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            activate(currentIndex);
            event.accepted = true;
            return;
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
            showAll = !showAll;
            event.accepted = true;
            return;
        }
        if (!searchField.activeFocus && event.text !== "" && event.text.charCodeAt(0) >= 0x20
            && (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) === 0) {
            searchField.text += event.text;
            searchField.forceActiveFocus();
            searchField.cursorPosition = searchField.text.length;
            event.accepted = true;
        }
    }

    PlasmaCore.Dialog {
        id: dialog
        title: "kiri-hotkeys"
        flags: Qt.Popup | Qt.FramelessWindowHint
        location: PlasmaCore.Types.Floating
        visible: false
        onWidthChanged: overlay.place()
        onHeightChanged: overlay.place()
        onVisibleChanged: {
            if (!visible) {
                overlay.closing = false;
                showAnimation.stop();
                hideAnimation.stop();
            }
        }

        // plain positioners and sizes worked out from the rows: a Layout here and the Dialog, which sizes itself
        // from this item, size each other in a loop
        mainItem: FocusScope {
            id: content
            focus: true
            readonly property int padding: Kirigami.Units.largeSpacing
            // room for the scroll bar next to the last column, which it would cover otherwise
            readonly property int innerWidth: Math.max(columnsRow.implicitWidth + (flick.interactive ? scrollBar.width + Kirigami.Units.smallSpacing : 0),
                overlay.columnWidth * Math.min(2, overlay.columnCount))
            width: innerWidth + padding * 2
            height: stack.implicitHeight + padding * 2
            Keys.onPressed: (event) => overlay.handleKey(event)

            Column {
                id: stack
                x: content.padding
                y: content.padding
                width: content.innerWidth
                spacing: Kirigami.Units.largeSpacing

                RowLayout {
                    width: parent.width
                    spacing: Kirigami.Units.smallSpacing
                    Kirigami.Heading {
                        level: 2
                        text: overlay.showAll ? "All Shortcuts" : "Important Hotkeys"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    PlasmaComponents3.ToolButton {
                        text: "Show all"
                        icon.name: "view-list-details"
                        checkable: true
                        checked: overlay.showAll
                        focusPolicy: Qt.NoFocus
                        onToggled: overlay.showAll = checked
                    }
                }

                PlasmaExtras.SearchField {
                    id: searchField
                    width: parent.width
                    visible: text !== ""
                    onVisibleChanged: {
                        if (!visible) {
                            content.forceActiveFocus();
                        }
                    }
                    Keys.onPressed: (event) => overlay.handleKey(event)
                }

                Flickable {
                    id: flick
                    width: parent.width
                    height: Math.max(overlay.rowHeight * 2, Math.min(columnsRow.implicitHeight, overlay.screenRect.height * 0.85 - Kirigami.Units.gridUnit * 8))
                    contentWidth: columnsRow.implicitWidth
                    contentHeight: columnsRow.implicitHeight
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    interactive: contentHeight > height

                    function ensureVisible(item) {
                        const pos = item.mapToItem(columnsRow, 0, 0);
                        if (pos.y < contentY) {
                            contentY = pos.y;
                        } else if (pos.y + item.height > contentY + height) {
                            contentY = pos.y + item.height - height;
                        }
                    }

                    PlasmaComponents3.ScrollBar.vertical: PlasmaComponents3.ScrollBar { id: scrollBar }

                    Row {
                        id: columnsRow
                        spacing: Kirigami.Units.gridUnit

                        Repeater {
                            model: overlay.view
                            delegate: Column {
                                id: columnItem
                                required property var modelData
                                width: overlay.columnWidth
                                spacing: Kirigami.Units.smallSpacing

                                Repeater {
                                    model: columnItem.modelData
                                    delegate: Column {
                                        id: sectionItem
                                        required property var modelData
                                        width: overlay.columnWidth

                                        Kirigami.Heading {
                                            level: 5
                                            text: sectionItem.modelData.title
                                            opacity: 0.7
                                            topPadding: Kirigami.Units.smallSpacing
                                            bottomPadding: Kirigami.Units.smallSpacing / 2
                                            leftPadding: Kirigami.Units.smallSpacing
                                            width: parent.width
                                            elide: Text.ElideRight
                                        }

                                        Repeater {
                                            model: sectionItem.modelData.entries
                                            delegate: EntryRow {}
                                        }
                                    }
                                }
                            }
                        }
                    }

                    PlasmaComponents3.Label {
                        // on the Flickable itself: its content item is as small as the empty list
                        parent: flick
                        visible: overlay.flat.length === 0
                        anchors.centerIn: parent
                        text: overlay.query !== "" ? "No shortcut matches" : "No shortcuts"
                        opacity: 0.7
                    }
                }

                RowLayout {
                    width: parent.width
                    PlasmaComponents3.CheckBox {
                        id: startupBox
                        text: "Show at startup"
                        focusPolicy: Qt.NoFocus
                        onToggled: {
                            store.showAtStartup = checked ? "true" : "false";
                            store.settingWas = String(overlay.skipSetting);
                            store.sync();
                        }
                    }
                    PlasmaComponents3.Label {
                        text: "Type to search · Enter opens the shortcut's settings · Tab shows all"
                        font: Kirigami.Theme.smallFont
                        opacity: 0.7
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignRight
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }
    component Keycap: Rectangle {
        property alias text: capLabel.text
        implicitWidth: Math.max(capLabel.implicitWidth + Kirigami.Units.smallSpacing * 2, implicitHeight)
        implicitHeight: capLabel.implicitHeight + 2
        radius: Kirigami.Units.cornerRadius - 1
        color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.14)
        border.width: 1
        border.color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.55)
        PlasmaComponents3.Label {
            id: capLabel
            anchors.centerIn: parent
            font: Kirigami.Theme.smallFont
            textFormat: Text.PlainText
        }
    }

    // the name is never cut: when the keys do not fit beside it they go under it, on the right, and a name longer
    // than the column wraps
    component EntryRow: Item {
        id: row
        required property var modelData
        readonly property var entry: modelData.entry
        readonly property bool current: overlay.currentIndex === modelData.index
        readonly property int margin: Kirigami.Units.smallSpacing
        readonly property int iconWidth: icon.visible ? icon.width + Kirigami.Units.smallSpacing : 0
        readonly property int innerWidth: width - margin * 2
        readonly property bool twoLines: iconWidth + nameMetrics.advanceWidth + Kirigami.Units.largeSpacing + keysRow.implicitWidth > innerWidth
        width: overlay.columnWidth
        height: twoLines ? Math.max(overlay.rowHeight, name.implicitHeight + keysRow.implicitHeight + margin * 2 + 2) : overlay.rowHeight

        onCurrentChanged: {
            // only keys scroll: rows moving under a still pointer would otherwise scroll the list away
            if (current && !overlay.hovering) {
                flick.ensureVisible(row);
            }
        }

        PlasmaExtras.Highlight {
            anchors.fill: parent
            visible: row.current
            hovered: true
            pressed: mouse.pressed
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onPositionChanged: {
                const cursor = Workspace.cursorPos;
                if (cursor.x === overlay.openCursor.x && cursor.y === overlay.openCursor.y) {
                    return;
                }
                overlay.hovering = true;
                overlay.currentIndex = row.modelData.index;
                overlay.hovering = false;
            }
            onClicked: overlay.activate(row.modelData.index)
        }

        TextMetrics {
            id: nameMetrics
            font: name.font
            text: row.entry.label
        }

        Kirigami.Icon {
            id: icon
            visible: row.entry.desktopFile !== ""
            source: visible ? overlay.desktopIcon(row.entry.desktopFile) : ""
            fallback: "application-x-executable"
            width: Kirigami.Units.iconSizes.small
            height: Kirigami.Units.iconSizes.small
            x: row.margin
            y: row.twoLines ? row.margin + (name.lineHeightPx - height) / 2 : (row.height - height) / 2
        }

        PlasmaComponents3.Label {
            id: name
            readonly property real lineHeightPx: nameMetrics.height
            x: row.margin + row.iconWidth
            y: row.twoLines ? row.margin : (row.height - height) / 2
            width: row.twoLines ? row.innerWidth - row.iconWidth : implicitWidth
            text: row.entry.label
            textFormat: Text.PlainText
            wrapMode: row.twoLines ? Text.Wrap : Text.NoWrap
        }

        Row {
            id: keysRow
            x: row.width - row.margin - width
            y: row.twoLines ? row.height - row.margin - height : (row.height - height) / 2
            spacing: Kirigami.Units.smallSpacing

            PlasmaComponents3.Label {
                visible: row.entry.keys.length === 0
                text: "not bound"
                font: Kirigami.Theme.smallFont
                opacity: 0.6
                anchors.verticalCenter: parent.verticalCenter
            }
            Repeater {
                model: row.entry.keys.slice(0, 2)
                delegate: Row {
                    id: keyItem
                    required property var modelData
                    required property int index
                    spacing: 2
                    anchors.verticalCenter: parent.verticalCenter
                    PlasmaComponents3.Label {
                        visible: keyItem.index > 0
                        text: "/ "
                        opacity: 0.5
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Repeater {
                        model: keyItem.modelData
                        delegate: Keycap {
                            required property string modelData
                            text: modelData
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                }
            }
        }
    }

    // an application's icon, from its .desktop file (QSettings reads it as an INI file)
    property var iconCache: ({})
    Component {
        id: desktopEntry
        QC.Settings {}
    }
    function desktopIcon(desktopFile) {
        if (iconCache[desktopFile] !== undefined) {
            return iconCache[desktopFile];
        }
        let icon = desktopFile.replace(/\.desktop$/, "");
        for (const dir of QC.StandardPaths.standardLocations(QC.StandardPaths.ApplicationsLocation)) {
            const settings = desktopEntry.createObject(overlay, { location: dir + "/" + desktopFile });
            const value = settings === null ? "" : String(settings.value("Desktop Entry/Icon", ""));
            if (settings !== null) {
                settings.destroy();
            }
            if (value !== "") {
                icon = value;
                break;
            }
        }
        iconCache[desktopFile] = icon;
        return icon;
    }

    ParallelAnimation {
        id: showAnimation
        NumberAnimation { target: dialog; property: "opacity"; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        NumberAnimation { target: content; property: "scale"; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
    }
    SequentialAnimation {
        id: hideAnimation
        ParallelAnimation {
            NumberAnimation { target: dialog; property: "opacity"; to: 0; duration: Kirigami.Units.shortDuration; easing.type: Easing.InCubic }
            NumberAnimation { target: content; property: "scale"; to: 0.96; duration: Kirigami.Units.shortDuration; easing.type: Easing.InCubic }
        }
        ScriptAction { script: dialog.visible = false }
    }
}
