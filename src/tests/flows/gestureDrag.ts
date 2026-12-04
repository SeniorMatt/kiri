// the window-drag touchpad gesture: a virtual pointer carries the focused tiled window, letting go drops it where the insert
// hint shows (between columns, or above or below a window of a column), a cancel or a drop near the start leaves it in place

function dragSetup() {
    const config = getDefaultConfig();
    config.centerGridWhenFits = false;
    const env = init(config);
    const [a, b, c] = env.workspaceMock.createClientsWithWidths(300, 300, 300);
    env.workspaceMock.activeWindow = c;
    return { ...env, a, b, c };
}

// drags the active window's pointer to (x, y) in steps and lets go (or cancels)
function dragTo(world: World, from: { x: number, y: number }, to: { x: number, y: number }, cancel = false) {
    const steps = 5;
    for (let i = 1; i <= steps; i++) {
        world.do((clientManager) => clientManager.gestureDragUpdate(1, (to.x - from.x) / steps, (to.y - from.y) / steps));
    }
    world.do((clientManager) => {
        clientManager.gestureDragFinish(cancel);
        clientManager.gestureDragEnded();
    });
}

function center(client: MockKwinClient) {
    const frame = client.getActualFrameGeometry();
    return { x: frame.x + frame.width / 2, y: frame.y + frame.height / 2 };
}

tests.register("Gesture drag: dropped in the gap left of the previous column it becomes a column there", 4, () => {
    const { world, a, b, c } = dragSetup();
    const bx = b.getActualFrameGeometry().x;
    const from = center(c);
    dragTo(world, from, { x: bx - gapH / 2, y: from.y });
    Assert.assert(a.getActualFrameGeometry().x < c.getActualFrameGeometry().x, { message: "C is right of A" });
    Assert.assert(c.getActualFrameGeometry().x < b.getActualFrameGeometry().x, { message: "C is left of B" });
    Assert.equal(c.getActualFrameGeometry().y, b.getActualFrameGeometry().y, { message: "in a column of its own" });
});

tests.register("Gesture drag: dropped on the lower part of the neighbour column it is stacked under its window", 4, () => {
    const { world, b, c } = dragSetup();
    const target = center(b);
    const from = center(c);
    dragTo(world, from, { x: target.x, y: tilingArea.y + tilingArea.height - 20 });
    Assert.equal(c.getActualFrameGeometry().x, b.getActualFrameGeometry().x, { message: "C is in B's column" });
    Assert.assert(c.getActualFrameGeometry().y > b.getActualFrameGeometry().y, { message: "under B" });
});

tests.register("Gesture drag: dropped on the upper part it is stacked above that window", 4, () => {
    const { world, b, c } = dragSetup();
    const target = center(b);
    const from = center(c);
    dragTo(world, from, { x: target.x, y: tilingArea.y + 10 });
    Assert.equal(c.getActualFrameGeometry().x, b.getActualFrameGeometry().x, { message: "C is in B's column" });
    Assert.assert(c.getActualFrameGeometry().y < b.getActualFrameGeometry().y, { message: "above B" });
});

tests.register("Gesture drag: a drop near where it started and a cancel leave everything in place", 4, () => {
    const { world, a, b, c } = dragSetup();
    const before = [a, b, c].map(client => JSON.stringify(client.getActualFrameGeometry()));
    const from = center(c);
    dragTo(world, from, { x: from.x + 30, y: from.y + 20 });
    Assert.equal([a, b, c].map(client => JSON.stringify(client.getActualFrameGeometry())).join(), before.join(), { message: "small move" });
    dragTo(world, from, { x: center(a).x, y: tilingArea.y + 10 }, true);
    Assert.equal([a, b, c].map(client => JSON.stringify(client.getActualFrameGeometry())).join(), before.join(), { message: "cancel" });
});

tests.register("Gesture drag: a window of a stacked column dropped at a gap becomes a column of its own", 4, () => {
    const { world, workspaceMock, qtMock, a, b, c } = dragSetup();
    workspaceMock.activeWindow = c;
    qtMock.fireShortcut("window-consume-or-expel-left"); // C goes under B
    Assert.equal(c.getActualFrameGeometry().x, b.getActualFrameGeometry().x, { message: "stacked" });
    workspaceMock.activeWindow = c;
    const ax = a.getActualFrameGeometry().x;
    const from = center(c);
    dragTo(world, from, { x: ax - gapH / 2 + 1, y: from.y });
    Assert.assert(c.getActualFrameGeometry().x !== b.getActualFrameGeometry().x, { message: "C left B's column" });
    Assert.assert(c.getActualFrameGeometry().x < a.getActualFrameGeometry().x || c.getActualFrameGeometry().x < b.getActualFrameGeometry().x, { message: "C is to the left" });
});

tests.register("Gesture drag: a floating window follows the pointer", 2, () => {
    const { world, workspaceMock, qtMock, c } = dragSetup();
    workspaceMock.activeWindow = c;
    qtMock.fireShortcut("window-toggle-floating");
    const before = c.getActualFrameGeometry();
    dragTo(world, center(c), { x: center(c).x + 100, y: center(c).y + 50 }, true);
    Assert.assert(Math.abs(c.getActualFrameGeometry().x - (before.x + 100)) < 1, { message: "moved right" });
    Assert.assert(Math.abs(c.getActualFrameGeometry().y - (before.y + 50)) < 1, { message: "moved down" });
});
