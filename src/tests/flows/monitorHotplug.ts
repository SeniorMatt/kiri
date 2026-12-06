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

// a dock or a hub may give a monitor another connector name when it is plugged in again: it is the same output
{
    const right = () => new MockQmlRect(800, 0, 800, 600);
    function plug(workspaceMock: MockWorkspace, name: string, identity: { manufacturer: string, model: string, serialNumber: string } | null) {
        workspaceMock.addOutput(name, right());
        if (identity !== null) {
            Object.assign(workspaceMock.screens[workspaceMock.screens.length - 1], identity);
        }
        workspaceMock.screensChanged.fire();
    }
    for (const [title, again, home] of [
        ["under another connector name", { manufacturer: "DEL", model: "U2720Q", serialNumber: "ABC123" }, true],
        ["another monitor under a new name", { manufacturer: "DEL", model: "U2720Q", serialNumber: "XYZ999" }, false],
        ["without an identity", null, false],
    ] as const) {
        tests.register("Multi-monitor: an output that comes back " + title + (home ? " gets its columns back" : " gets none"), 3, () => {
            const { workspaceMock } = init(getDefaultConfig());
            workspaceMock.setOutputs(["DP-1", screen], ["DP-5", right()]);
            Object.assign(workspaceMock.screens[1], { manufacturer: "DEL", model: "U2720Q", serialNumber: "ABC123" });
            workspaceMock.screensChanged.fire();
            const [a] = workspaceMock.createClientsWithWidths(200);
            const [c, d] = workspaceMock.createClientsWithFrames(new MockQmlRect(900, 100, 200, 300), new MockQmlRect(900, 100, 200, 300));
            workspaceMock.activeWindow = d;
            workspaceMock.removeOutput("DP-5");
            for (const client of [c, d]) {
                const frame = client.getFrameGeometryCopy();
                client.frameGeometry = new MockQmlRect(frame.x - 800, frame.y, frame.width, frame.height);
            }
            workspaceMock.screensChanged.fire();
            plug(workspaceMock, "DP-7", again);
            const onRight = (client: MockKwinClient) => client.getActualFrameGeometry().x >= 800;
            Assert.equal(onRight(a), false);
            Assert.equal(onRight(c), home, { message: "the first window of the output" });
            Assert.equal(onRight(d), home, { message: "the second one" });
        });
    }

    tests.register("Multi-monitor: an output swapped for the same monitor under a new name in one step keeps its columns", 3, () => {
        const { workspaceMock } = init(getDefaultConfig());
        workspaceMock.setOutputs(["DP-1", screen], ["DP-5", right()]);
        Object.assign(workspaceMock.screens[1], { manufacturer: "DEL", model: "U2720Q", serialNumber: "ABC123" });
        workspaceMock.screensChanged.fire();
        const [a] = workspaceMock.createClientsWithWidths(200);
        const [c] = workspaceMock.createClientsWithFrames(new MockQmlRect(900, 100, 200, 300));
        workspaceMock.removeOutput("DP-5");
        workspaceMock.addOutput("DP-7", right());
        Object.assign(workspaceMock.screens[1], { manufacturer: "DEL", model: "U2720Q", serialNumber: "ABC123" });
        workspaceMock.screensChanged.fire();
        Assert.assert(a.getActualFrameGeometry().x < 800, { message: "the first window stays" });
        Assert.assert(c.getActualFrameGeometry().x >= 800, { message: "the other one is on the renamed output: " + c.getActualFrameGeometry().x });
    });
}
