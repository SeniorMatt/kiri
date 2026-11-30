{
    const meta = 0x10000000;
    const shift = 0x02000000;
    const key = (text: string) => parseKeySequence(text)!;
    // kglobalaccel's KGlobalShortcutInfo as the bridge hands it over
    const info = (component: string, componentFriendly: string, action: string, friendly: string, keys: number[]) =>
        [action, friendly, component, componentFriendly, "default", "Default Context", keys, []];

    tests.register("Hotkey overlay: key names", 1, () => {
        Assert.equalArrays(HotkeyOverlay.keyParts(meta | shift | 0x48), ["Meta", "Shift", "H"]);
        Assert.equalArrays(HotkeyOverlay.keyParts(key("Meta+Ctrl+Left")), ["Meta", "Ctrl", "Left"]);
        Assert.equalArrays(HotkeyOverlay.keyParts(key("Alt+F4")), ["Alt", "F4"]);
        Assert.equalArrays(HotkeyOverlay.keyParts(key("Print")), ["Print"]);
        Assert.equalArrays(HotkeyOverlay.keyParts(key("Meta+Space")), ["Meta", "Space"]);
        Assert.equalArrays(HotkeyOverlay.keyParts(key("Meta+/")), ["Meta", "/"]);
        Assert.equalArrays(HotkeyOverlay.keyParts(0x01000072), ["Volume Up"]);
        Assert.equalArrays(HotkeyOverlay.keyParts(0x010000b2), ["Brightness Up"]);
    });

    tests.register("Hotkey overlay: a key Kiri registers in two spellings shows once", 1, () => {
        // Meta+Shift+/ and the Meta+? KWin sends for it on a US layout (shiftedSymbolVariant)
        const keys = parseKeys(["Meta+Shift+/"]);
        Assert.equal(keys.length, 2);
        Assert.equal(JSON.stringify(HotkeyOverlay.displayKeys(keys)), JSON.stringify([["Meta", "Shift", "/"]]));
        Assert.equal(JSON.stringify(HotkeyOverlay.displayKeys([key("Meta+Q"), key("Alt+F4"), key("Meta+Q")])),
            JSON.stringify([["Meta", "Q"], ["Alt", "F4"]]));
    });

    tests.register("Hotkey overlay: every listed action is one of Kiri's", 1, () => {
        const empty: any = {};
        const names = new Set(getShortcuts(empty, empty).map(shortcut => shortcut.name));
        const model = HotkeyOverlay.buildModel([], [], false);
        let count = 0;
        for (const section of model.important) {
            for (const entry of section.entries) {
                Assert.assert(names.has(entry.id), { message: "unknown action " + entry.id });
                Assert.equal(entry.keys.length, 0);
                count++;
            }
        }
        Assert.assert(count >= 20, { message: "about niri's twenty: " + count });
        Assert.equalArrays(model.important.map(section => section.title), ["Focus", "Move", "Columns & sizes", "Desktops", "Overview & mode"]);
    });

    tests.register("Hotkey overlay: lists", 1, () => {
        const kiri = [
            info("kiri", "Kiri", "focus-left", "Focus: column left", [key("Meta+H"), key("Meta+Left")]),
            info("kiri", "Kiri", "window-close", "Window: close", [key("Meta+Q")]),
            info("kiri", "Kiri", "column-toggle-tabbed", "Column: toggle tabbed", []),
            info("kiri", "Kiri", "show-hotkey-overlay", "Kiri: Show hotkey overlay", parseKeys(["Meta+Shift+/"])),
            info("kiri", "Kiri", "gesture-thing", "Kiri internal: something", []),
        ];
        const others = [
            [
                info("kwin", "KWin", "Window Close", "Close Window", [key("Alt+F4")]),
                info("kwin", "KWin", "Quick Tile Window to the Left", "Quick Tile Window to the Left", [key("Meta+Left")]), // Kiri took it
                info("kwin", "KWin", "Kill Window", "Kill Window", []),
            ],
            [
                info("org.kde.konsole.desktop", "Konsole", "_launch", "Launch Konsole", [key("Ctrl+Alt+T")]),
                info("org.kde.konsole.desktop", "Konsole", "NewTab", "Open a New Tab", []),
            ],
            [
                info("org.kde.spectacle.desktop", "Spectacle", "_launch", "Launch Spectacle", [key("Print")]),
                info("org.kde.spectacle.desktop", "Spectacle", "RectangularRegionScreenShot", "Capture Rectangular Region", [key("Meta+Shift+S")]),
            ],
            [info("org.kde.dolphin.desktop", "Dolphin", "_launch", "Launch Dolphin", [])],
            [info("kiri-mode.desktop", "Switch Kiri / Plasma", "_launch", "Switch Kiri / Plasma", [key("Meta+Ctrl+Shift+K")])],
        ];
        const model = HotkeyOverlay.buildModel(kiri, others, false);

        const focus = model.important.find(section => section.title === "Focus")!;
        const left = focus.entries.find(entry => entry.id === "focus-left")!;
        Assert.equal(left.label, "Focus column on the left");
        Assert.equal(JSON.stringify(left.keys), JSON.stringify([["Meta", "H"], ["Meta", "Left"]]));
        Assert.equal(left.kiri, true);
        const tabbed = model.important.find(section => section.title === "Columns & sizes")!.entries.find(entry => entry.id === "column-toggle-tabbed")!;
        Assert.equal(tabbed.keys.length, 0);
        const overlay = model.important.find(section => section.title === "Overview & mode")!.entries.find(entry => entry.id === "show-hotkey-overlay")!;
        Assert.equal(JSON.stringify(overlay.keys), JSON.stringify([["Meta", "Shift", "/"]]));

        // only the applications' bound shortcuts; "_launch" is the program's name
        const apps = model.important[model.important.length - 1];
        Assert.equal(apps.title, "Applications");
        // only what starts a program: Spectacle's capture modes are in the full list
        Assert.equalArrays(apps.entries.map(entry => entry.label), ["Konsole", "Spectacle"]);
        Assert.equal(apps.entries[0].desktopFile, "org.kde.konsole.desktop");
        Assert.equal(apps.entries[0].component, "org.kde.konsole.desktop");
        Assert.equal(apps.entries[0].kiri, false);
        const modes = model.important.find(section => section.title === "Overview & mode")!;
        Assert.equal(modes.entries[modes.entries.length - 1].label, "Switch Kiri / Plasma");
        Assert.equal(modes.entries[modes.entries.length - 1].component, "kiri-mode.desktop");

        // everything: Kiri's groups in the order of the settings page, then the other components by name
        Assert.equalArrays(model.all.map(section => section.title), ["Kiri: Focus", "Kiri: Column", "Kiri: Window", "Kiri: Kiri", "Konsole", "KWin", "Spectacle", "Switch Kiri / Plasma"]);
        Assert.equalArrays(model.all[1].entries.map(entry => entry.label), ["Toggle tabbed"]);
        Assert.equalArrays(model.all.find(section => section.title === "Spectacle")!.entries.map(entry => entry.label),
            ["Capture Rectangular Region", "Spectacle"]);
        const kwin = model.all.find(section => section.title === "KWin")!;
        Assert.equalArrays(kwin.entries.map(entry => entry.label), ["Close Window"]);

        // hide-not-bound
        const bound = HotkeyOverlay.buildModel(kiri, others, true);
        Assert.assert(bound.important.every(section => section.entries.every(entry => entry.keys.length > 0)));
        Assert.assert(bound.all.every(section => section.title !== "Kiri: Column"));
    });

    tests.register("Hotkey overlay: D-Bus replies as QML hands them over", 1, () => {
        const listLike = (...items: any[]) => {
            const result: any = { length: items.length };
            items.forEach((item, i) => { result[i] = item; });
            return result;
        };
        const reply = listLike(listLike({ value: "_launch" }, { value: "Konsole" }, listLike({ value: 201326676 })), listLike());
        Assert.equal(JSON.stringify(HotkeyOverlay.plainValue(reply)), JSON.stringify([["_launch", "Konsole", [201326676]], []]));
        Assert.equal(HotkeyOverlay.plainValue({ value: { value: "/component/kiri" } }), "/component/kiri");
        Assert.equal(HotkeyOverlay.plainValue("x"), "x");
    });

    tests.register("Hotkey overlay: filter", 1, () => {
        const sections = [
            { title: "Focus", entries: [
                { id: "focus-left", label: "Focus column on the left", keys: [["Meta", "H"]], kiri: true, desktopFile: "", component: "kiri" },
                { id: "focus-right", label: "Focus column on the right", keys: [], kiri: true, desktopFile: "", component: "kiri" },
            ] },
            { title: "Applications", entries: [
                { id: "org.kde.konsole.desktop/_launch", label: "Konsole", keys: [["Ctrl", "Alt", "T"]], kiri: false, desktopFile: "org.kde.konsole.desktop", component: "org.kde.konsole.desktop" },
            ] },
        ];
        const labels = (query: string) => HotkeyOverlay.filter(sections, query).flatMap(section => section.entries.map(entry => entry.label));
        Assert.equal(HotkeyOverlay.filter(sections, "  ").length, 2);
        Assert.equalArrays(labels("left"), ["Focus column on the left"]);
        Assert.equalArrays(labels("FOCUS right"), ["Focus column on the right"]);
        Assert.equalArrays(labels("meta+h"), ["Focus column on the left"]);
        Assert.equalArrays(labels("ctrl t"), ["Konsole"]);
        Assert.equalArrays(labels("applications"), ["Konsole"]);
        Assert.equalArrays(labels("not bound"), ["Focus column on the right"]);
        Assert.equalArrays(labels("nothing like it"), []);
        Assert.equal(HotkeyOverlay.filter(sections, "konsole").length, 1);
    });

    tests.register("Hotkey overlay: columns", 1, () => {
        const section = (title: string, n: number) => ({ title: title, entries: Array.from({ length: n }, (_, i) => (
            { id: title + i, label: title + i, keys: [], kiri: true, desktopFile: "", component: "kiri" })) });
        const sections = [section("a", 5), section("b", 6), section("c", 6), section("d", 4), section("e", 3), section("f", 4)];
        const columns = HotkeyOverlay.columns(sections, 3);
        Assert.equal(columns.length, 3);
        Assert.equalArrays(columns.flat().map(s => s.title), ["a", "b", "c", "d", "e", "f"]);
        const heights = columns.map(column => column.reduce((sum, s) => sum + s.entries.length + 2, 0));
        Assert.assert(Math.max(...heights) - Math.min(...heights) <= 8, { message: "balanced: " + heights });
        Assert.equal(HotkeyOverlay.columns(sections.slice(0, 1), 3).length, 1);
        Assert.equal(HotkeyOverlay.columns([], 3).length, 0);
        Assert.equal(HotkeyOverlay.columns(sections, 1).length, 1);
    });

    tests.register("Hotkey overlay: shown at startup the first time, then as the setting and the check box say", 1, () => {
        const state = (shown: boolean, override = "", base = "") => ({ shown: shown, override: override, base: base });
        Assert.equal(HotkeyOverlay.showNow(true, state(false)), true); // the very first start
        Assert.equal(HotkeyOverlay.showNow(true, state(true)), false);
        Assert.equal(HotkeyOverlay.showNow(false, state(true)), true); // niri's default: every start
        // the box was ticked while the setting said skip: shown, until the setting is changed
        Assert.equal(HotkeyOverlay.showNow(true, state(true, "true", "true")), true);
        Assert.equal(HotkeyOverlay.showNow(false, state(true, "true", "true")), true);
        Assert.equal(HotkeyOverlay.showNow(false, state(true, "false", "true")), true);
        Assert.equal(HotkeyOverlay.showNow(false, state(true, "false", "false")), false);
        Assert.equal(HotkeyOverlay.showAtStartup(true, state(true, "true", "true")), true);
        Assert.equal(HotkeyOverlay.showAtStartup(true, state(true, "true", "false")), false);
    });

    tests.register("Hotkey overlay: niri import", 1, () => {
        const skip = NiriImport.parse("hotkey-overlay { skip-at-startup; hide-not-bound; }\nbinds { Mod+Shift+Slash { show-hotkey-overlay; } }");
        Assert.equal(skip.settings["hotkeyOverlaySkipAtStartup"], true);
        Assert.equal(skip.settings["hotkeyOverlayHideNotBound"], true);
        Assert.equalArrays(skip.shortcutKeys["show-hotkey-overlay"], ["Meta+Shift+/"]);
        Assert.assert(!skip.skipped.some(line => line.includes("hotkey")), { message: skip.skipped.join("\n") });
        // niri shows it at every start unless skip-at-startup is there
        const shown = NiriImport.parse("hotkey-overlay { }");
        Assert.equal(shown.settings["hotkeyOverlaySkipAtStartup"], false);
        Assert.equal(shown.settings["hotkeyOverlayHideNotBound"], false);
        Assert.equal(NiriImport.parse("layout { gaps 4; }").settings["hotkeyOverlaySkipAtStartup"], undefined);
    });
}
