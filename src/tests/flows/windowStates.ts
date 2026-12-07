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

    tests.register("Opens full-screen, leaves full-screen: the default column width applies", 10, () => {
        const config = cfg();
        config.defaultColumnWidth = "0.5";
        const { client } = openFullScreen(config, 250);
        client.fullScreen = false;
        Assert.equal(client.getActualFrameGeometry().width, Math.floor((tilingArea.width - gapH) / 2), { message: "default width" });
    });
}
