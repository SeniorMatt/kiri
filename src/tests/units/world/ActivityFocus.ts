tests.register("activateWindow stays on the current activity", 1, () => {
    Workspace = new MockWorkspace();
    const own = new MockKwinClient();
    const other = new MockKwinClient();
    other.activities = ["another-activity"];
    const everywhere = new MockKwinClient();
    everywhere.activities = [];

    Assert.assert(isOnShownDesktop(own));
    Assert.assert(!isOnShownDesktop(other));
    Assert.assert(isOnShownDesktop(everywhere));

    (Workspace as any).activeWindow = null;
    activateWindow(other as any, "test");
    Assert.assert(Workspace.activeWindow === null, { message: "a window of another activity was activated" });
    activateWindow(own as any, "test");
    Assert.assert(Workspace.activeWindow === (own as any));
});
