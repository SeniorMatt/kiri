// issue 132: closing windows must leave the strip where the centering mode puts it, as niri does
{
    type Mode = "grouped" | "centered" | "fits";

    function setup(mode: Mode, count: number) {
        const config = getDefaultConfig();
        config.scrollingLazy = mode === "fits";
        config.scrollingOnOverflow = false;
        config.scrollingGrouped = mode === "grouped";
        config.scrollingCentered = mode === "centered";
        config.centerGridWhenFits = mode === "fits";
        config.alwaysCenterSingleColumn = false;
        const { qtMock, workspaceMock, world } = init(config);
        const clients = workspaceMock.createClientsWithWidths(...Array(count).fill(Math.floor((tilingArea.width - gapH) / 2)));
        const desktop = (world as any).desktopManager.getCurrentDesktop() as Desktop;
        return { qtMock, workspaceMock, clients, desktop, world };
    }

    // what the mode demands: a strip that fits is centered, otherwise the focused column is placed by the scroller
    // a strip that fits is centered
    function check(desktop: Desktop, what: string, focusMoved: boolean) {
        const got = desktop.getScrollX();
        const focused = desktop.grid.getLastFocusedColumn();
        if (focused === null) {
            return;
        }
        if (desktop.grid.getWidth() <= desktop.tilingArea.width) {
            Assert.equal(got, Math.round((desktop.grid.getWidth() - desktop.tilingArea.width) / 2), { message: what + ": a strip that fits is centered" });
            return;
        }
        if (focusMoved) {
            // niri re-centers when the active column changes because the old one closed
            desktop.scrollToColumn(focused, true);
            Assert.equal(got, desktop.getScrollX(), { message: what + ": the focused column is placed by the scroller" });
        }
    }

    // every pair of first closes, then the rest from the left
    function closingOrders() {
        const orders: number[][] = [];
        for (let a = 0; a < 5; a++) {
            for (let b = 0; b < 5; b++) {
                if (a !== b) {
                    orders.push([a, b, ...[0, 1, 2, 3, 4].filter(i => i !== a && i !== b)]);
                }
            }
        }
        return orders;
    }

    // the closes come seconds apart: KWin's own pick right before a close is told apart by time
    function withClock(run: (later: () => void) => void) {
        const realNow = Date.now;
        // the fake time stays in the past: a stamp kept by the code from the future would look recent to the tests after
        let t = realNow() - 3_000_000;
        try {
            Date.now = () => t;
            run(() => { t += 2000; });
        } finally {
            Date.now = realNow;
        }
    }

    for (const mode of ["grouped", "centered", "fits"] as Mode[]) {
        tests.register(`close centering (${mode}): every focus and closing order of 5 columns`, 3, () => {
            withClock(later => {
                for (const focus of [0, 1, 2, 3, 4]) {
                    for (const order of closingOrders()) {
                        const { workspaceMock, clients, desktop, world } = setup(mode, 5);
                        try {
                            later();
                            workspaceMock.activeWindow = clients[focus];
                            for (const i of order) {
                                later();
                                const focusMoved = workspaceMock.activeWindow === clients[i];
                                workspaceMock.removeWindow(clients[i]);
                                if (desktop.grid.getFirstColumn() !== null) {
                                    check(desktop, `focus ${focus}, order ${order.join("")}, after closing ${i}`, focusMoved && mode !== "fits");
                                }
                            }
                        } finally {
                            world.destroy(); // its timers must not reach into the next test
                        }
                    }
                }
            });
        });
    }
}
