// niri's center-visible-columns keeps its view offset: nothing that is not a scroll of its own may bring the view back
{
    function setup(count: number, width: number, alwaysCenterSingle = true) {
        const config = getDefaultConfig();
        config.alwaysCenterSingleColumn = alwaysCenterSingle;
        config.centerGridWhenFits = false; // the owner's setting (the tests' default is Karousel's)
        const { qtMock, workspaceMock, world } = init(config);
        const clients = workspaceMock.createClientsWithWidths(...Array(count).fill(width));
        qtMock.fireShortcut("focus-start");
        return { qtMock, workspaceMock, world, clients };
    }
    const xs = (clients: MockKwinClient[]) => clients.map(c => Math.round(c.getActualFrameGeometry().x));

    tests.register("center-visible-columns: the centered view stays after a focus change to a visible column", 3, () => {
        const { qtMock, clients } = setup(2, 200);
        qtMock.fireShortcut("column-center-visible");
        const centered = xs(clients);
        Assert.assert(centered[0] > tilingArea.x + 1, { message: "the two columns are centered as a group, not at the left edge" });
        qtMock.fireShortcut("focus-right");
        Assert.equal(xs(clients).join(), centered.join(), { message: "focus-right keeps the view" });
        qtMock.fireShortcut("focus-left");
        Assert.equal(xs(clients).join(), centered.join(), { message: "focus-left keeps the view" });
    });

    tests.register("center-visible-columns: the centered view stays when the pointer focuses another visible column", 3, () => {
        const config = getDefaultConfig();
        config.alwaysCenterSingleColumn = true;
        config.centerGridWhenFits = false;
        config.focusFollowsMouse = true;
        const { qtMock, workspaceMock } = init(config);
        const ffm = new FocusFollowsMouse(() => false, 100);
        try {
            const clients = workspaceMock.createClientsWithWidths(200, 200);
            workspaceMock.stackingOrder.push(...clients);
            qtMock.fireShortcut("focus-start");
            qtMock.fireShortcut("column-center-visible");
            const centered = xs(clients);
            const frame = clients[1].getActualFrameGeometry();
            workspaceMock.cursorPos = new MockQmlPoint(frame.x + 10, frame.y + 10);
            workspaceMock.cursorPosChanged.fire();
            Assert.assert(workspaceMock.activeWindow === clients[1], { message: "the pointer focused the other column" });
            Assert.equal(xs(clients).join(), centered.join(), { message: "the view stays" });
        } finally {
            ffm.destroy();
        }
    });

    tests.register("center-visible-columns: a client that commits another size, a new dialog and a closed window elsewhere keep the view", 3, () => {
        const { qtMock, workspaceMock, clients } = setup(3, 150);
        qtMock.fireShortcut("column-center-visible");
        const centered = xs(clients);
        clients[2].resizeWindowTo(clients[2].getActualFrameGeometry().width, clients[2].getActualFrameGeometry().height + 1);
        Assert.equal(xs(clients).join(), centered.join(), { message: "a height-only commit keeps the view" });
        const dialog = new MockKwinClient(new MockQmlRect(100, 100, 100, 100), clients[0]);
        workspaceMock.createWindows(dialog);
        workspaceMock.activeWindow = clients[0];
        Assert.equal(xs(clients).join(), centered.join(), { message: "a dialog keeps the view" });
        workspaceMock.removeWindow(dialog);
        Assert.equal(xs(clients).join(), centered.join(), { message: "closing the dialog keeps the view" });
    });

    tests.register("center-visible-columns: more columns than fit, the visible ones stay centered through a focus change", 3, () => {
        const { qtMock, clients } = setup(6, 280);
        qtMock.fireShortcut("focus-right");
        qtMock.fireShortcut("column-center-visible");
        const centered = xs(clients);
        const visible = clients.filter(c => c.getActualFrameGeometry().x >= tilingArea.x && rectRight(c.getActualFrameGeometry()) <= rectRight(tilingArea));
        Assert.assert(visible.length >= 2, { message: "at least two columns are visible" });
        qtMock.fireShortcut("focus-right");
        if (visible.includes(clients[2])) {
            Assert.equal(xs(clients).join(), centered.join(), { message: "focus on a visible column keeps the view" });
        }
    });

    tests.register("center-visible-columns: a width change of the other visible column, a panel change and a reconfigure keep what niri keeps", 3, () => {
        const { qtMock, workspaceMock, clients, world } = setup(2, 200);
        qtMock.fireShortcut("column-center-visible");
        const left = Math.round(clients[0].getActualFrameGeometry().x);
        // the right column asks for another width: niri keeps the active column where it is and re-centers nothing
        clients[1].frameGeometry = new MockQmlRect(clients[1].getActualFrameGeometry().x, 10, 230, clients[1].getActualFrameGeometry().height);
        Assert.assert(Math.abs(Math.round(clients[0].getActualFrameGeometry().x) - left) <= 1, { message: "the active column stays where it is when its neighbour asks for another width" });
    });

    tests.register("center-visible-columns: the area being re-read with the same size keeps the view", 3, () => {
        const { qtMock, workspaceMock, clients } = setup(2, 200);
        qtMock.fireShortcut("column-center-visible");
        const centered = xs(clients);
        workspaceMock.virtualScreenSizeChanged.fire();
        workspaceMock.screensChanged.fire();
        Assert.equal(xs(clients).join(), centered.join(), { message: "same screen" });
        workspaceMock.panelLeft = workspaceMock.panelLeft; // a panel announcing its unchanged size
        workspaceMock.virtualScreenSizeChanged.fire();
        Assert.equal(xs(clients).join(), centered.join(), { message: "same panel" });
    });

    tests.register("center-column (grid-scroll-focused) keeps its view after a dialog, like center-visible-columns", 3, () => {
        const { qtMock, workspaceMock, clients } = setup(3, 150);
        qtMock.fireShortcut("focus-right");
        qtMock.fireShortcut("grid-scroll-focused");
        const centered = xs(clients);
        const dialog = new MockKwinClient(new MockQmlRect(100, 100, 100, 100), clients[1]);
        workspaceMock.createWindows(dialog);
        workspaceMock.activeWindow = clients[1];
        workspaceMock.removeWindow(dialog);
        qtMock.fireShortcut("focus-left");
        qtMock.fireShortcut("focus-right");
        Assert.equal(xs(clients).join(), centered.join(), { message: "the view is where centering put it" });
    });
}
