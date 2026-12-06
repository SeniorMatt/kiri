// a column peeking past the edge of its output lies over the next output (the decorations effect only clips the picture),
// but the pointer there is on the neighbour output's own window
tests.register("Focus follows mouse: a column that peeks over the edge of its output is not hovered on the other output", 1, () => {
    const { workspaceMock } = init(getDefaultConfig());
    workspaceMock.setOutputs(["DP-1", screen], ["DP-2", new MockQmlRect(800, 0, 800, 600)]);
    const [a, b] = workspaceMock.createClientsWithWidths(500, 500);
    const [c] = workspaceMock.createClientsWithFrames(new MockQmlRect(900, 100, 700, 300));
    workspaceMock.stackingOrder.push(c, a, b);
    workspaceMock.activeWindow = a;
    const fb = b.getActualFrameGeometry();
    Assert.assert(rectRight(fb) > 800 + 20, { message: "setup: b peeks over the edge of the first output: " + rectRight(fb) });
    const ffm = new FocusFollowsMouse(() => false, 100);
    try {
        const frameC = c.getActualFrameGeometry();
        const x = Math.round(Math.max(frameC.x, 805) + 10);
        const y = Math.round(frameC.y + 50);
        ffmTestHover(workspaceMock, 300, 300);
        ffmTestHover(workspaceMock, x, y);
        Assert.assert(workspaceMock.activeWindow === c, { message: "the window of the second output is focused, not the one that peeks over" });
    } finally {
        ffm.destroy();
    }
});
