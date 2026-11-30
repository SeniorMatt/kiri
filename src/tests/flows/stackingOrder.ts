// Windows in a column are stacked like niri draws its tiles (Column::tiles_in_render_order, front to back): the active
// tile, then the tiles above it in column order, then the ones below it. Only the active tile's shadow falls on the others.

tests.register("Stacking: the tiles of a column are stacked like niri's render order", 1, () => {
    for (const focus of [0, 1, 2, 3]) {
        const { qtMock, workspaceMock, world } = init(getDefaultConfig());
        workspaceMock.createClients(4);
        // all four in one column: the first column takes the next one's window three times
        qtMock.fireShortcut("focus-1");
        for (let i = 0; i < 3; i++) {
            qtMock.fireShortcut("window-consume-into-column");
        }
        let order: KwinClient[] = [];
        world.do((cm, dm) => {
            order = dm.getCurrentDesktop()!.grid.getColumns()[0].getWindows().map(w => w.client.kwinClient);
        });
        Assert.equal(order.length, 4);
        // KWin's stack is in column order; the last focus change below must put it right
        workspaceMock.stackingOrder.length = 0;
        workspaceMock.stackingOrder.push(...order);
        workspaceMock.raised.length = 0;
        for (let i = 0; i < 3; i++) {
            qtMock.fireShortcut("focus-up");
        }
        for (let i = 0; i < focus; i++) {
            qtMock.fireShortcut("focus-down");
        }
        if (focus === 0) {
            qtMock.fireShortcut("focus-down");
            qtMock.fireShortcut("focus-up");
        }
        const frontToBack = [order[focus], ...order.slice(0, focus), ...order.slice(focus + 1)];
        const expected = frontToBack.reverse().map(c => order.indexOf(c)).join(",");
        Assert.equal(workspaceMock.raised.slice(-4).map(c => order.indexOf(c)).join(","), expected, { message: "focus " + focus });
    }
});

tests.register("Stacking: a floating window is marked for the effect (its shadow stays above the tiled windows)", 1, () => {
    const { qtMock, workspaceMock } = init(getDefaultConfig());
    const [a, b] = workspaceMock.createClients(2);
    Assert.equal(JSON.parse(lastWindowDecorationsJson)[String(b.internalId)], undefined);
    qtMock.fireShortcut("window-toggle-floating");
    Assert.equal(JSON.parse(lastWindowDecorationsJson)[String(b.internalId)]?.floating, true);
    Assert.equal(JSON.parse(lastWindowDecorationsJson)[String(a.internalId)], undefined);
    qtMock.fireShortcut("window-toggle-floating");
    Assert.equal(JSON.parse(lastWindowDecorationsJson)[String(b.internalId)], undefined);
});
