// centered scrolling: a KWin-maximized first or last column reaches past the tiling area, so the limits of the view
// must count its overflow (gridX); scrolled all the way to either end it sits exactly on the screen edge
for (const last of [false, true]) {
    tests.register(`Centered scrolling: a maximized ${last ? "last" : "first"} column ends on the screen edge`, 5, () => {
        const config = getDefaultConfig();
        config.scrollingLazy = false;
        config.scrollingCentered = true;
        config.scrollingOnOverflow = false;
        config.tileMaximized = true;
        const { workspaceMock, world } = init(config);
        const [a, b] = workspaceMock.createClientsWithWidths(300, 300);
        const target = last ? b : a;
        workspaceMock.activeWindow = last ? a : b;
        target.setMaximize(true, true);
        world.do((clientManager, desktopManager) => {
            desktopManager.getCurrentDesktop()!.setScroll(last ? 5000 : -5000, false);
        });
        const frame = target.getActualFrameGeometry();
        Assert.equal(frame.x, last ? screen.width - frame.width : 0);
        Assert.equal(frame.width, screen.width);
    });
}
