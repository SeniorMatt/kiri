// window-tile-left / -right / -up / -down (the touchpad gesture actions, also keyboard-bindable): the column takes half
// the width against that edge, the full width, or goes back; a floating window is tiled first

function tileSetup() {
    const config = getDefaultConfig();
    config.centerGridWhenFits = false;
    const env = init(config);
    const [a, b, c] = env.workspaceMock.createClientsWithWidths(300, 300, 300);
    env.workspaceMock.activeWindow = b;
    return { ...env, a, b, c };
}

tests.register("Window tile: left makes the column half the width against the left edge", 4, () => {
    const { qtMock, workspaceMock, b } = tileSetup();
    qtMock.fireShortcut("window-tile-left");
    const frame = b.getActualFrameGeometry();
    Assert.equal(frame.width, Math.floor((tilingArea.width - gapH) / 2), { message: "half the width" });
    Assert.equal(frame.x, tilingArea.x, { message: "against the left edge" });
});

tests.register("Window tile: right puts the column against the right edge", 4, () => {
    const { qtMock, b } = tileSetup();
    qtMock.fireShortcut("window-tile-right");
    const frame = b.getActualFrameGeometry();
    Assert.equal(frame.width, Math.floor((tilingArea.width - gapH) / 2), { message: "half the width" });
    Assert.equal(rectRight(frame), rectRight(tilingArea), { message: "against the right edge" });
});

tests.register("Window tile: up is the full width, down goes back to the width before", 4, () => {
    const { qtMock, b } = tileSetup();
    qtMock.fireShortcut("window-tile-left");
    qtMock.fireShortcut("window-tile-up");
    Assert.equal(b.getActualFrameGeometry().width, tilingArea.width, { message: "full width" });
    qtMock.fireShortcut("window-tile-down");
    Assert.equal(b.getActualFrameGeometry().width, 300, { message: "the width before the first tile" });
});

tests.register("Window tile: a floating window is tiled by tile-right, tile-down floats it again", 4, () => {
    const { qtMock, workspaceMock, world, b } = tileSetup();
    const clientManager = getClientManager(world);
    qtMock.fireShortcut("window-toggle-floating");
    Assert.notTiledClient(clientManager, b);
    qtMock.fireShortcut("window-tile-right");
    Assert.tiledClient(clientManager, b);
    Assert.equal(b.getActualFrameGeometry().width, Math.floor((tilingArea.width - gapH) / 2), { message: "half the width" });
    qtMock.fireShortcut("window-tile-down");
    Assert.notTiledClient(clientManager, b);
});

tests.register("Window tile: no default keys", 1, () => {
    const names = getKeyBindings({} as any, {} as any).filter(binding => binding.name.startsWith("window-tile-"));
    Assert.equal(names.length, 4);
    Assert.equal(names.every(binding => (binding.defaultKeys ?? []).length === 0), true);
});
