// Closing or hiding the last floating window returns the focus to the tiled window focused before it (#101, #102)

function floatFocused(qtMock: MockQt, workspaceMock: MockWorkspace, client: MockKwinClient) {
    workspaceMock.activeWindow = client;
    qtMock.fireShortcut("window-toggle-floating");
    workspaceMock.activeWindow = client;
}

function removeWithKwinPick(workspaceMock: MockWorkspace, closed: MockKwinClient, pick: MockKwinClient) {
    workspaceMock.activeWindow = pick;
    workspaceMock.windows.splice(workspaceMock.windows.indexOf(closed), 1);
    workspaceMock.windowRemoved.fire(closed);
}

tests.register("Floating close: the window focused before it gets the focus, not KWin's pick", 5, () => {
    const { qtMock, workspaceMock, world } = init(getDefaultConfig());
    const [a, b, f] = workspaceMock.createClients(3);
    workspaceMock.activeWindow = a;
    workspaceMock.activeWindow = b;
    floatFocused(qtMock, workspaceMock, f);
    removeWithKwinPick(workspaceMock, f, b);
    Assert.equal(workspaceMock.activeWindow, b);
});

tests.register("Floating close: same when a newly opened floating window was focused", 5, () => {
    const { qtMock, workspaceMock, world } = init(getDefaultConfig());
    const [a, b, f] = workspaceMock.createClients(3);
    workspaceMock.activeWindow = a;
    workspaceMock.activeWindow = b;
    floatFocused(qtMock, workspaceMock, f);
    removeWithKwinPick(workspaceMock, f, b);
    Assert.equal(workspaceMock.activeWindow, b);
});

tests.register("Floating close: two floating windows closed in turn", 5, () => {
    const { qtMock, workspaceMock, world } = init(getDefaultConfig());
    const [a, b, f1, f2] = workspaceMock.createClients(4);
    workspaceMock.stackingOrder.push(a, b, f1, f2);
    workspaceMock.activeWindow = a;
    workspaceMock.activeWindow = b;
    floatFocused(qtMock, workspaceMock, f1);
    floatFocused(qtMock, workspaceMock, f2);
    removeWithKwinPick(workspaceMock, f2, f1);
    Assert.equal(workspaceMock.activeWindow, f1, { message: "first close" });
    removeWithKwinPick(workspaceMock, f1, b);
    Assert.equal(workspaceMock.activeWindow, b);
});

tests.register("Floating minimize: the window focused before it gets the focus", 5, () => {
    const { qtMock, workspaceMock, world } = init(getDefaultConfig());
    const [a, b, f] = workspaceMock.createClients(3);
    workspaceMock.activeWindow = a;
    workspaceMock.activeWindow = b;
    floatFocused(qtMock, workspaceMock, f);
    workspaceMock.activeWindow = b;
    f.minimized = true;
    Assert.equal(workspaceMock.activeWindow, b);
});

tests.register("Floating close: KWin's pick of an older window does not decide either", 5, () => {
    const { qtMock, workspaceMock, world } = init(getDefaultConfig());
    const [a, b, f] = workspaceMock.createClients(3);
    workspaceMock.activeWindow = a;
    workspaceMock.activeWindow = b;
    floatFocused(qtMock, workspaceMock, f);
    removeWithKwinPick(workspaceMock, f, a);
    Assert.equal(workspaceMock.activeWindow, b);
});
