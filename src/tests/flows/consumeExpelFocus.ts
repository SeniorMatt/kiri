// niri's consume-or-expel-window-left/right: the moved window keeps the focus and the view moves like niri's

function consumeExpelDesktop(world: World) {
    let desktop: Desktop|null = null;
    world.do((cm, dm) => { desktop = dm.getCurrentDesktop() ?? null; });
    return desktop!;
}

function consumeExpelColumns(world: World, clients: MockKwinClient[]) {
    const desktop = consumeExpelDesktop(world);
    const names = new Map(clients.map((client, i) => [client as KwinClient, "abcdefghij"[i]]));
    return desktop.grid.getColumns().map(column => column.getWindows().map(w => names.get(w.client.kwinClient)).join("")).join(" ");
}

tests.register("Consume or expel: the cursor warp does not hand the focus to the window under the old frames", 1, () => {
    // a window that changes size keeps its old frame until it commits: the warp lands where the moved window will be,
    // which can still be inside the old frame of a neighbour
    const config = getDefaultConfig();
    config.cursorFollowsFocus = true;
    const { qtMock, workspaceMock, world } = init(config);
    const clients = workspaceMock.createClients(10); // wider than the screen together, so the view stays
    const b = clients[1];
    workspaceMock.stackingOrder.push(...clients);
    qtMock.fireShortcut("focus-2");
    const frame = b.getActualFrameGeometry();
    workspaceMock.cursorPos = new MockQmlPoint(frame.x + frame.width / 2, frame.y + frame.height / 2);
    const ffm = new FocusFollowsMouse(() => false, 100);
    try {
        clients.forEach(client => { client.slowClient = true; });
        const steps: [string, string][] = [
            ["window-consume-or-expel-left", "ab c"],
            ["window-consume-or-expel-right", "a b c"],
            ["window-consume-or-expel-right", "a cb"],
            ["window-consume-or-expel-left", "a b c"],
            ["window-consume-or-expel-left", "ab c"],
            ["window-consume-or-expel-left", "b a c"],
        ];
        for (const [shortcut, columns] of steps) {
            qtMock.fireShortcut(shortcut);
            Assert.equal(consumeExpelColumns(world, clients).split(" ").slice(0, columns.split(" ").length).join(" "), columns, { message: shortcut });
            Assert.assert(workspaceMock.activeWindow === b, { message: `${shortcut} (${columns}): the moved window keeps the focus before the commit` });
            clients.forEach(client => client.commitRequestedGeometry());
            Assert.assert(workspaceMock.activeWindow === b, { message: `${shortcut} (${columns}): the moved window keeps the focus after the commit` });
            Assert.assert(rectContainsPoint(b.getActualFrameGeometry(), workspaceMock.cursorPos), { message: `${shortcut}: the pointer is on the moved window` });
        }
    } finally {
        ffm.destroy();
    }
});

tests.register("Consume or expel: the view moves like niri's", 1, () => {
    const config = getDefaultConfig();
    const { qtMock, workspaceMock, world } = init(config);
    const clients = workspaceMock.createClients(10); // wider than the screen together
    const [b, c, f, g] = [clients[1], clients[2], clients[5], clients[6]];
    const desktop = consumeExpelDesktop(world);
    const width = desktop.tilingArea.width;
    const columnOf = (client: MockKwinClient) => desktop.grid.getColumns().find(column => column.getWindows().some(w => w.client.kwinClient === client))!;
    const fit = (scrollX: number, column: Column) => {
        if (column.getLeft() < scrollX) {
            return column.getLeft();
        }
        return column.getRight() > scrollX + width ? column.getRight() - width : scrollX;
    };

    // consume left: the view stays where it is, then the column the window joins is fitted
    qtMock.fireShortcut("focus-8");
    qtMock.fireShortcut("focus-4");
    qtMock.fireShortcut("focus-3");
    let before = desktop.getScrollX();
    Assert.assert(before > 0, { message: "invalid test setup: the view is scrolled" });
    qtMock.fireShortcut("window-consume-or-expel-left"); // [a] [bc] [d] ...
    Assert.equal(consumeExpelColumns(world, clients), "a bc d e f g h i j");
    Assert.assert(workspaceMock.activeWindow === c);
    Assert.equal(desktop.getScrollX(), fit(before, columnOf(b)), { message: "consume left" });

    // expel left: the view stays on the column the window leaves, then the new column is fitted
    before = desktop.getScrollX();
    const sourceLeft = columnOf(b).getLeft();
    qtMock.fireShortcut("window-consume-or-expel-left"); // [a] [c] [b] [d] ...
    Assert.equal(consumeExpelColumns(world, clients), "a c b d e f g h i j");
    Assert.assert(workspaceMock.activeWindow === c);
    Assert.equal(desktop.getScrollX(), fit(before + columnOf(b).getLeft() - sourceLeft, columnOf(c)), { message: "expel left" });

    // consume right: the column the window joins slides into its place and the view stays
    qtMock.fireShortcut("focus-8");
    qtMock.fireShortcut("focus-6");
    before = desktop.getScrollX();
    qtMock.fireShortcut("window-consume-or-expel-right"); // ... [e] [gf] [h] ...
    Assert.equal(consumeExpelColumns(world, clients), "a c b d e gf h i j");
    Assert.assert(workspaceMock.activeWindow === f);
    Assert.equal(desktop.getScrollX(), before, { message: "consume right: niri keeps the view" });

    // expel right: the view stays and the new column is fitted
    qtMock.fireShortcut("window-consume-or-expel-right"); // ... [g] [f] [h] ...
    Assert.equal(consumeExpelColumns(world, clients), "a c b d e g f h i j");
    Assert.assert(workspaceMock.activeWindow === f);
    Assert.equal(desktop.getScrollX(), fit(before, columnOf(f)), { message: "expel right" });
    Assert.equal(columnOf(f).getWidth(), columnOf(g).getWidth(), { message: "the new column has the width of the old one" });
});

tests.register("Consume or expel: a consume to the right does not fit the wider column it joins", 1, () => {
    // niri's active column index stays and points at the column joined, which slides into the window's place: the view
    // is not moved even when that column now sticks out
    const config = getDefaultConfig();
    const { qtMock, workspaceMock, world } = init(config);
    const clients = workspaceMock.createClients(10);
    const desktop = consumeExpelDesktop(world);
    const width = desktop.tilingArea.width;
    qtMock.fireShortcut("focus-5");
    const columnE = desktop.grid.getColumns()[4];
    for (let i = 0; i < 20 && columnE.getWidth() < width * 0.6; i++) {
        qtMock.fireShortcut("column-width-increase");
    }
    qtMock.fireShortcut("focus-1");
    qtMock.fireShortcut("focus-4");
    const before = desktop.getScrollX();
    const columnD = desktop.grid.getColumns()[3];
    Assert.assert(columnD.getLeft() + columnE.getWidth() > before + width, { message: "invalid test setup: the joined column sticks out" });
    qtMock.fireShortcut("window-consume-or-expel-right");
    Assert.equal(consumeExpelColumns(world, clients), "a b c ed f g h i j");
    Assert.assert(workspaceMock.activeWindow === clients[3]);
    Assert.equal(desktop.getScrollX(), before, { message: "the view stays" });
});
