// regressions found by comparing with niri's source

tests.register("A column wider than the view is left-aligned, whatever the scroller (niri)", 3, () => {
    // niri compute_new_view_offset(_centered): a column that is not narrower than the working area is left-aligned
    for (const mode of ["lazy", "centered", "on-overflow"]) {
        const config = getDefaultConfig();
        config.scrollingLazy = mode === "lazy";
        config.scrollingCentered = mode === "centered";
        config.scrollingOnOverflow = mode === "on-overflow";
        config.columnWidthSet = "100%, +300";
        const { qtMock, workspaceMock, world } = init(config);

        const [a, b] = workspaceMock.createClientsWithWidths(300, 300);
        workspaceMock.activeWindow = b;
        qtMock.fireShortcut("column-width-set-1");
        qtMock.fireShortcut("column-width-set-2");
        Assert.equal(b.getActualFrameGeometry().width, tilingArea.width + 300, { message: mode });
        Assert.equal(b.getActualFrameGeometry().x, tilingArea.x, { message: `${mode}: the wide column starts at the left edge` });

        qtMock.fireShortcut("focus-left");
        qtMock.fireShortcut("focus-right");
        Assert.equal(b.getActualFrameGeometry().x, tilingArea.x, { message: `${mode}: focusing it again left-aligns it` });
        qtMock.fireShortcut("grid-scroll-focused");
        Assert.equal(b.getActualFrameGeometry().x, tilingArea.x, { message: `${mode}: center-column leaves it left-aligned` });
    }
});
