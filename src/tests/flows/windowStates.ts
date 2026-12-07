// niri: window states that follow each other (floating round trip, full-screen at open, maximize while full-screen)
{
    function cfg() {
        const config = getDefaultConfig();
        config.tileFullScreen = true;
        config.tileMaximized = true;
        return config;
    }

    // niri's floating remove_tile: the column gets the width the floating window has (Fixed(tile_expected_or_current_size().w))
    tests.register("Float round trip: a window that was not resized while floating comes back with its column width", 10, () => {
        const { qtMock, workspaceMock, world } = init(cfg());
        const clientManager = getClientManager(world);
        const [a, b, c] = workspaceMock.createClientsWithWidths(300, 300, 300);
        workspaceMock.activeWindow = b;
        qtMock.fireShortcut("column-width-increase");
        const width = b.getActualFrameGeometry().width;
        Assert.assert(width !== 300, { message: "the column was resized" });
        qtMock.fireShortcut("window-toggle-floating");
        Assert.notTiledClient(clientManager, b);
        qtMock.fireShortcut("window-toggle-floating");
        Assert.tiledClient(clientManager, b);
        Assert.equal(b.getActualFrameGeometry().width, width, { message: "the old column width" });
        qtMock.fireShortcut("window-toggle-floating");
        qtMock.fireShortcut("window-toggle-floating");
        Assert.equal(b.getActualFrameGeometry().width, width, { message: "the old column width, second round trip" });
    });

    tests.register("Float round trip: the width the floating window has is the column width (niri)", 10, () => {
        const { qtMock, workspaceMock, world } = init(cfg());
        const [a, b, c] = workspaceMock.createClientsWithWidths(300, 300, 300);
        workspaceMock.activeWindow = b;
        qtMock.fireShortcut("column-width-increase");
        qtMock.fireShortcut("window-toggle-floating");
        const frame = b.getFrameGeometryCopy();
        frame.width = 250;
        b.frameGeometry = frame; // the user resizes the floating window
        qtMock.fireShortcut("window-toggle-floating");
        Assert.equal(b.getActualFrameGeometry().width, 250, { message: "its floating width" });
    });

    // a window that opens full-screen: its column is as wide as a window that opens normally gets (niri resolves the
    // default column width, or the window's own size, without looking at the full-screen state)
    function openFullScreen(config: Config, width: number) {
        const { qtMock, workspaceMock, world } = init(config);
        const [a, b] = workspaceMock.createClientsWithWidths(300, 300);
        const client = new MockKwinClient(new MockQmlRect(10, 10, width, 300));
        client.caption = "Client full";
        client.fullScreen = true;
        workspaceMock.windows.push(client);
        workspaceMock.windowAdded.fire(client);
        return { qtMock, workspaceMock, world, a, b, client };
    }

    tests.register("Opens full-screen, leaves full-screen: the column has the window's own width", 10, () => {
        const { client, world } = openFullScreen(cfg(), 250);
        Assert.assert(client.fullScreen);
        Assert.tiledClient(getClientManager(world), client);
        client.fullScreen = false;
        Assert.equal(client.getActualFrameGeometry().width, 250, { message: "own width" });
    });

    tests.register("Opens full-screen, leaves full-screen: the default column width applies", 10, () => {
        const config = cfg();
        config.defaultColumnWidth = "0.5";
        const { client } = openFullScreen(config, 250);
        client.fullScreen = false;
        Assert.equal(client.getActualFrameGeometry().width, Math.floor((tilingArea.width - gapH) / 2), { message: "default width" });
    });

    for (const tileFullScreen of [true, false]) {
        tests.register("Maximize while full-screen: full-screen wins, leaving it shows maximized (tileFullScreen " + tileFullScreen + ")", 10, () => {
            const config = cfg();
            config.tileFullScreen = tileFullScreen;
            const { qtMock, workspaceMock } = init(config);
            const [a, b, c] = workspaceMock.createClientsWithWidths(300, 300, 300);
            workspaceMock.activeWindow = a;
            a.setMaximize(true, true); // the control: maximized without full-screen
            const maximizedFrame = a.getActualFrameGeometry().clone();
            workspaceMock.activeWindow = b;
            b.fullScreen = true;
            const fullScreenFrame = b.getActualFrameGeometry().clone();
            qtMock.fireShortcut("window-set-maximized-to-edges");
            Assert.assert(b.fullScreen, { message: "still full-screen" });
            Assert.equalRects(b.getActualFrameGeometry(), fullScreenFrame, { message: "the frame stays full-screen" });
            b.fullScreen = false;
            Assert.assert(b.maximizedHorizontally && b.maximizedVertically, { message: "maximized after full-screen" });
            Assert.equal(b.getActualFrameGeometry().width, maximizedFrame.width, { message: "maximized width" });
            Assert.equal(b.getActualFrameGeometry().height, maximizedFrame.height, { message: "maximized height" });
            qtMock.fireShortcut("window-unset-maximized-to-edges");
            Assert.assert(!b.maximizedHorizontally && !b.maximizedVertically);
            Assert.equal(b.getActualFrameGeometry().height, tilingArea.height, { message: "back to a tile" });
        });

        tests.register("Maximize while full-screen: unset before leaving cancels it (tileFullScreen " + tileFullScreen + ")", 10, () => {
            const config = cfg();
            config.tileFullScreen = tileFullScreen;
            const { qtMock, workspaceMock } = init(config);
            const [a, b] = workspaceMock.createClientsWithWidths(300, 300);
            workspaceMock.activeWindow = b;
            b.fullScreen = true;
            qtMock.fireShortcut("window-set-maximized-to-edges");
            qtMock.fireShortcut("window-unset-maximized-to-edges");
            b.fullScreen = false;
            Assert.assert(!b.maximizedHorizontally && !b.maximizedVertically);
            Assert.equal(b.getActualFrameGeometry().width, 300, { message: "its own width" });
        });

        tests.register("Maximize while full-screen: a script call on the client is ignored like KWin does (tileFullScreen " + tileFullScreen + ")", 10, () => {
            const config = cfg();
            config.tileFullScreen = tileFullScreen;
            const { workspaceMock } = init(config);
            const [a, b] = workspaceMock.createClientsWithWidths(300, 300);
            workspaceMock.activeWindow = b;
            b.fullScreen = true;
            b.setMaximize(true, true);
            b.fullScreen = false;
            Assert.assert(!b.maximizedHorizontally && !b.maximizedVertically);
            Assert.equal(b.getActualFrameGeometry().width, 300, { message: "back as a tile" });
        });
    }
}
