// niri's clean_up_workspaces never removes the active workspace, and nothing else is removed while it is shown
tests.register("Dynamic desktops: closing every window of the current desktop keeps it and the view on it", 10, () => {
    const config = getDefaultConfig();
    config.dynamicDesktops = true;
    const { qtMock, workspaceMock, world } = init(config);
    const [a, b, c] = workspaceMock.createClients(3);
    const [d1] = workspaceMock.desktops;
    workspaceMock.activeWindow = b;
    qtMock.fireShortcut("window-move-to-next-desktop");
    workspaceMock.activeWindow = c;
    qtMock.fireShortcut("window-move-to-next-desktop"); // d1: a; d2: b, c; d3: empty
    const d2 = workspaceMock.currentDesktop;
    Assert.assert(d2 !== d1 && workspaceMock.desktops.length === 3, { message: "set up" });
    const count = workspaceMock.desktops.length;
    workspaceMock.removeWindow(c);
    workspaceMock.removeWindow(b);
    MockQmlTimer.flush();
    Assert.assert(workspaceMock.currentDesktop === d2, { message: "the view stays on the desktop that was emptied" });
    Assert.assert(workspaceMock.desktops.includes(d2), { message: "the emptied current desktop is kept" });
    Assert.equal(workspaceMock.desktops.length, count - 1, { message: "the extra empty desktop below goes at once" });
    Assert.assert(workspaceMock.desktops[workspaceMock.desktops.length - 1] === d2, { message: "the emptied desktop is the bottom one now" });
    // only when the user leaves it, it goes
    workspaceMock.currentDesktop = d1;
    MockQmlTimer.flush();
    Assert.assert(workspaceMock.desktops.includes(d2) && workspaceMock.desktops.length === 2, { message: "left, but it is the one empty desktop at the bottom: kept" });
});

// niri's remove_window: an empty workspace that is not the active one goes at once
tests.register("Dynamic desktops: a desktop emptied while another one is shown goes at once", 5, () => {
    const config = getDefaultConfig();
    config.dynamicDesktops = true;
    const { qtMock, workspaceMock, world } = init(config);
    const [a, b, c] = workspaceMock.createClients(3);
    const [d1] = workspaceMock.desktops;
    workspaceMock.activeWindow = b;
    qtMock.fireShortcut("window-move-to-next-desktop");
    workspaceMock.activeWindow = c;
    qtMock.fireShortcut("window-move-to-next-desktop"); // d1: a; d2: b, c; d3: empty
    const d2 = workspaceMock.currentDesktop;
    workspaceMock.currentDesktop = d1;
    workspaceMock.removeWindow(b);
    workspaceMock.removeWindow(c);
    MockQmlTimer.flush();
    Assert.assert(!workspaceMock.desktops.includes(d2), { message: "the desktop emptied while another one is shown goes" });
    Assert.assert(workspaceMock.currentDesktop === d1, { message: "the view stays where it was" });

});
