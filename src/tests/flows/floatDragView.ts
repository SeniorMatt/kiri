// niri: dragging a floating window never moves the view of the strip

function floatDragSnapshot(world: World, tiled: MockKwinClient[]) {
    const desktop = (world as any).desktopManager.getCurrentDesktop() as Desktop;
    return desktop.getScrollX() + "|" + tiled.map(c => {
        const f = c.getFrameGeometryCopy();
        return `${f.x},${f.y},${f.width},${f.height}`;
    }).join(";");
}

function floatDragSteps(): QmlPoint[] {
    const steps: QmlPoint[] = [];
    const push = (dx: number, dy: number, n: number) => {
        for (let i = 0; i < n; i++) {
            steps.push(new MockQmlPoint(dx, dy));
        }
    };
    push(-20, 0, 40);  // far to the left edge
    push(20, 5, 90);   // all the way to the right edge
    push(-20, -5, 50);
    push(0, 20, 10);
    push(0, -20, 10);
    return steps;
}

for (const transient of [true, false]) {
    tests.register(`Float drag: a floating ${transient ? "dialog" : "window"} never scrolls the strip`, 3, () => {
        const config = getDefaultConfig();
        config.untileOnDrag = true;
        config.dropToTile = true;
        config.focusFollowsMouse = true;
        const { qtMock, workspaceMock, world } = init(config);
        const clientManager = getClientManager(world);
        const [a, b, c] = workspaceMock.createClientsWithWidths(700, 700, 700);
        workspaceMock.activeWindow = a;
        const dialog = new MockKwinClient(new MockQmlRect(300, 200, 400, 300), transient ? a : null);
        workspaceMock.createWindows(dialog);
        if (!transient) {
            clientManager.floatKwinClient(dialog);
        }
        workspaceMock.activeWindow = dialog;

        workspaceMock.stackingOrder.push(a, b, c, dialog);
        const ffm = new FocusFollowsMouse(() => false, 100);
        const hover = () => workspaceMock.cursorPosChanged.fire();
        const before = floatDragSnapshot(world, [a, b, c]);
        workspaceMock.cursorPos = new MockQmlPoint(500, 300);
        const steps = floatDragSteps();
        const log: string[] = [];
        workspaceMock.moveWindow(dialog, ...steps.flatMap(step => [step, hover, () => { log.push(floatDragSnapshot(world, [a, b, c])); }]));
        // also check during the drag
        workspaceMock.cursorPos = new MockQmlPoint(500, 300);
        const during: string[] = [];
        workspaceMock.moveWindow(dialog, ...steps.flatMap(step => [step, hover, () => { during.push(floatDragSnapshot(world, [a, b, c])); }]));
        for (const snapshot of log.concat(during)) {
            Assert.equal(snapshot, before, { message: "the strip stays still" });
        }
        Assert.equal(floatDragSnapshot(world, [a, b, c]), before, { message: "the strip stays still after the release" });
        ffm.destroy();
        Assert.assert(!transient || clientManager.findTiledWindow(dialog) === clientManager.findTiledWindow(a), { message: "still the parent's dialog" });
    });
}
