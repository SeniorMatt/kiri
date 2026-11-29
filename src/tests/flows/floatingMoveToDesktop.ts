function makeFloating(workspaceMock: MockWorkspace, qtMock: MockQt, client: MockKwinClient) {
    workspaceMock.activeWindow = client;
    qtMock.fireShortcut("window-toggle-floating");
    workspaceMock.activeWindow = client;
}

function frameOf(client: MockKwinClient) {
    const f = client.getFrameGeometryCopy();
    return [Math.round(f.x), Math.round(f.y), Math.round(f.width), Math.round(f.height)];
}

tests.register("Floating window: move to next/previous desktop", 1, () => {
    const { qtMock, workspaceMock } = init(getDefaultConfig());
    const [tiled, floating] = workspaceMock.createClientsWithFrames(
        new MockQmlRect(0, 0, 100, 100), new MockQmlRect(300, 300, 120, 90));
    makeFloating(workspaceMock, qtMock, floating);
    const desktop0 = workspaceMock.desktops[0];
    const desktop1 = workspaceMock.desktops[1];
    const frame = frameOf(floating);

    qtMock.fireShortcut("column-move-to-next-desktop");
    Assert.equalArrays(floating.desktops, [desktop1]);
    Assert.equal(workspaceMock.currentDesktop, desktop1);
    Assert.equal(workspaceMock.activeWindow, floating);
    Assert.equalArrays(frameOf(floating), frame);
    Assert.equalArrays(tiled.desktops, [desktop0]);
    qtMock.fireShortcut("window-toggle-floating");
    qtMock.fireShortcut("window-toggle-floating");
    Assert.equalArrays(floating.desktops, [desktop1]);

    qtMock.fireShortcut("window-move-to-previous-desktop");
    Assert.equalArrays(floating.desktops, [desktop0]);
    Assert.equal(workspaceMock.currentDesktop, desktop0);
    Assert.equal(workspaceMock.activeWindow, floating);
    Assert.equalArrays(frameOf(floating), frame);

    qtMock.fireShortcut("window-move-to-next-desktop");
    Assert.equalArrays(floating.desktops, [desktop1]);
});

tests.register("Floating window: move to desktop by number and without focus", 1, () => {
    const { qtMock, workspaceMock } = init(getDefaultConfig());
    const [tiled, floating] = workspaceMock.createClientsWithFrames(
        new MockQmlRect(0, 0, 100, 100), new MockQmlRect(300, 300, 120, 90));
    makeFloating(workspaceMock, qtMock, floating);
    const desktop0 = workspaceMock.desktops[0];
    const desktop1 = workspaceMock.desktops[1];
    const frame = frameOf(floating);

    qtMock.fireShortcut("window-move-to-desktop-2");
    Assert.equalArrays(floating.desktops, [desktop1]);
    Assert.equal(workspaceMock.currentDesktop, desktop1);
    Assert.equal(workspaceMock.activeWindow, floating);

    qtMock.fireShortcut("column-move-to-desktop-1");
    Assert.equalArrays(floating.desktops, [desktop0]);
    Assert.equal(workspaceMock.currentDesktop, desktop0);

    qtMock.fireShortcut("column-move-to-desktop-no-focus-2");
    Assert.equalArrays(floating.desktops, [desktop1]);
    Assert.equal(workspaceMock.currentDesktop, desktop0);
    Assert.equal(workspaceMock.activeWindow, tiled);
    Assert.equalArrays(frameOf(floating), frame);

    workspaceMock.activeWindow = null;
    qtMock.fireShortcut("window-move-to-next-desktop-no-focus");
    Assert.equalArrays(floating.desktops, [desktop1]);

    workspaceMock.activeWindow = tiled;
    qtMock.fireShortcut("column-move-to-next-desktop-no-focus");
    Assert.equalArrays(tiled.desktops, [desktop1]);
    Assert.equalArrays(floating.desktops, [desktop1]);
    Assert.equal(workspaceMock.currentDesktop, desktop0);
});

tests.register("Floating window: move to a named desktop", 1, () => {
    const config = getDefaultConfig();
    config.dynamicDesktops = true;
    config.namedDesktops = JSON.stringify(["browser", "chat"]);
    config.desktopBindNames = JSON.stringify(["browser", "chat"]);
    const { qtMock, workspaceMock } = init(config);
    const named = workspaceMock.desktops.slice(0, 2);
    const [floating] = workspaceMock.createClients(1);
    makeFloating(workspaceMock, qtMock, floating);

    qtMock.fireShortcut("column-move-to-desktop-named-2");
    Assert.equalArrays(floating.desktops, [named[1]]);
    Assert.equal(workspaceMock.currentDesktop, named[1]);
    Assert.equal(workspaceMock.activeWindow, floating);
    qtMock.fireShortcut("window-move-to-desktop-named-1");
    Assert.equalArrays(floating.desktops, [named[0]]);
});

tests.register("Tiled window: move to desktop keys unchanged with a floating window around", 1, () => {
    const { qtMock, workspaceMock } = init(getDefaultConfig());
    const [tiled, floating] = workspaceMock.createClients(2);
    makeFloating(workspaceMock, qtMock, floating);
    workspaceMock.activeWindow = tiled;
    const desktop1 = workspaceMock.desktops[1];
    qtMock.fireShortcut("column-move-to-next-desktop");
    Assert.equalArrays(tiled.desktops, [desktop1]);
    Assert.equalArrays(floating.desktops, [workspaceMock.desktops[0]]);
    Assert.equal(workspaceMock.activeWindow, tiled);
});
