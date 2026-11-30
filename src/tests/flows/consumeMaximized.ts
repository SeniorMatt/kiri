// niri's add_tile_at: a column that gets a second window leaves its maximized or full-screen mode, whichever of the two
// windows had it, and both are tiled in the column
{
    interface Setup { name: string, tileMaximized: boolean, tileFullScreen: boolean, enter: (client: MockKwinClient) => void, isOn: (client: MockKwinClient) => boolean }
    const setups: Setup[] = [];
    for (const inGrid of [true, false]) {
        setups.push({
            name: `maximized (tileMaximized ${inGrid ? "on" : "off"})`, tileMaximized: inGrid, tileFullScreen: true,
            enter: client => client.setMaximize(true, true), isOn: client => client.maximizedHorizontally || client.maximizedVertically,
        });
        setups.push({
            name: `full screen (tileFullScreen ${inGrid ? "on" : "off"})`, tileMaximized: true, tileFullScreen: inGrid,
            enter: client => { client.fullScreen = true; }, isOn: client => client.fullScreen,
        });
    }

    for (const setup of setups) {
        for (const movedHasIt of [true, false]) {
            tests.register(`Consume into a column: ${setup.name}, ${movedHasIt ? "the moved window" : "the window in the column"}`, 1, () => {
                const config = getDefaultConfig();
                config.tileMaximized = setup.tileMaximized;
                config.tileFullScreen = setup.tileFullScreen;
                const { qtMock, workspaceMock } = init(config);
                const [a, b, c] = workspaceMock.createClientsWithWidths(300, 300, 300);
                const special = movedHasIt ? b : a;
                workspaceMock.activeWindow = special;
                setup.enter(special);
                Assert.assert(setup.isOn(special), { message: "invalid test setup" });
                workspaceMock.activeWindow = b;
                qtMock.fireShortcut("window-consume-or-expel-left");

                Assert.assert(!setup.isOn(special), { message: "the column left the mode" });
                Assert.equal(workspaceMock.activeWindow, b);
                const frameA = a.getActualFrameGeometry();
                const frameB = b.getActualFrameGeometry();
                Assert.equal(frameA.x, frameB.x, { message: "one column" });
                Assert.equal(frameA.width, 300, { message: "the column keeps its width" });
                Assert.equal(frameB.width, 300);
                Assert.assert(rectBottom(frameA) <= frameB.y, { message: "the moved window is below the other one, not over it" });
                Assert.assert(c.getActualFrameGeometry().x > rectRight(frameA));

                // focusing the windows again does not bring the mode back
                workspaceMock.activeWindow = c;
                workspaceMock.activeWindow = special;
                Assert.assert(!setup.isOn(special), { message: "not again on focus" });
            });
        }
    }
}
