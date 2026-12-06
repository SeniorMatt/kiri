tests.register("i18n: texts are unchanged without a translator and placeholders are filled", 1, () => {
    setTranslator(null);
    Assert.equal(tr("Close"), "Close");
    Assert.equal(tr("%1 of %2", 1, "x"), "1 of x");
    Assert.equal(trc("a context", "Spawn %1", "Kate"), "Spawn Kate");
    Assert.equal(trp("%1 window", "%1 windows", 1), "1 window");
    Assert.equal(trp("%1 window", "%1 windows", 3), "3 windows");
    Assert.equal(trNoop("Later"), "Later");
    Assert.equal(trLanguage(), "en");
    // an argument that was not given leaves its placeholder
    Assert.equal(tr("%1 and %2", "a"), "a and %2");
});

tests.register("i18n: a translator is used for texts, contexts, plurals and the language", 1, () => {
    setTranslator((context, text, plural, count) => {
        if (context !== "") {
            return context === "The ISO code of the language of this translation, two letters, keep it as it is in English only" ? "ru" : `[${context}] ${text}`;
        }
        return plural !== "" ? (count === 1 ? "один %1" : "много %1") : text.toUpperCase().replace("%1", "%1");
    });
    try {
        Assert.equal(tr("close %1", 5), "CLOSE 5");
        Assert.equal(trc("menu", "Close"), "[menu] Close");
        Assert.equal(trp("%1 window", "%1 windows", 1), "один 1");
        Assert.equal(trp("%1 window", "%1 windows", 7), "много 7");
        Assert.equal(trLanguage(), "ru");
        // the overlay's titles of niri's list are translated, the user's own titles are not
        const rows = HotkeyOverlay.buildModel([], [], false, "");
        Assert.equal(rows[0].title, "SHOW IMPORTANT HOTKEYS");
        const own = HotkeyOverlay.buildModel([], [], false, JSON.stringify({ "window-close": "My close" }));
        Assert.equal(own.find(row => row.id === "window-close")!.title, "My close");
        // translated descriptions: other languages keep the case of the translation
        Assert.equal(HotkeyOverlay.overlayTitle("Фокус: столбец слева"), "Столбец слева");
    } finally {
        setTranslator(null);
    }
});
