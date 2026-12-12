// What the script tells the compiled effects (issue 156): a channel is sent when its content changed, once per update
{
    const channels = ["windowOutputs", "windowOpacities", "parkedPositions", "visualPositions", "windowDecorations", "urgentWindows", "tabGroups"];

    function withChannels(run: (sent: Record<string, number>, values: Record<string, string>) => void) {
        const original = qmlBase;
        const sent: Record<string, number> = {};
        const values: Record<string, string> = {};
        const bridge: any = { decorationsEffect: true, tabIndicators: [] };
        for (const name of channels) {
            sent[name] = 0;
            Object.defineProperty(bridge, name, { set: (json: string) => { sent[name]++; values[name] = json; }, get: () => values[name] });
        }
        qmlBase = new Proxy(bridge, { get: (target, property) => property in target ? target[property] : () => {} });
        MockQmlTimer.deferIntervals.add(0); // the safety-net timer of the channels fires when the test says so
        try {
            run(sent, values);
        } finally {
            MockQmlTimer.deferIntervals.delete(0);
            MockQmlTimer.flush();
            qmlBase = original;
            dirtyChannels.clear();
            tabIndicatorsByDesktop.clear();
            lastTabIndicatorsJson = "[]";
            lastTabGroupsJson = "[]";
            lastUrgentWindowsJson = "[]";
            lastWindowOutputsJson = "{}";
            lastWindowOpacitiesJson = "{}";
            lastParkedPositionsJson = "{}";
            lastVisualPositionsJson = "{}";
        }
    }

    const total = (sent: Record<string, number>) => channels.reduce((n, name) => n + sent[name], 0);

    tests.register("Effect channels: an update that changes nothing sends nothing", 1, () => {
        const config = getDefaultConfig();
        const { qtMock, workspaceMock, world } = init(config);
        workspaceMock.createClients(4);
        withChannels((sent) => {
            qtMock.fireShortcut("focus-right");
            qtMock.fireShortcut("focus-left");
            MockQmlTimer.flush();
            const before = total(sent);
            for (let i = 0; i < 5; i++) {
                world.do(() => {});
            }
            qtMock.fireShortcut("focus-left");
            MockQmlTimer.flush();
            Assert.equal(total(sent) - before, 0, { message: "no-op updates sent " + JSON.stringify(sent) });
        });
    });

    tests.register("Effect channels: many changes in one update are one send, a real change is sent", 1, () => {
        const config = getDefaultConfig();
        const { workspaceMock, world } = init(config);
        const clients = workspaceMock.createClients(6);
        withChannels((sent, values) => {
            world.do(() => {
                for (const client of clients) {
                    setWindowOpacity(String(client.internalId), 0.5);
                    setWindowOutput(String(client.internalId), "DP-1");
                }
                setParkedPosition("x", [1, 2]);
                setParkedPosition("x", [3, 4]);
            });
            Assert.equal(sent["windowOpacities"], 1, { message: "opacities" });
            Assert.equal(sent["windowOutputs"], 1, { message: "outputs" });
            Assert.equal(sent["parkedPositions"], 1, { message: "parked" });
            Assert.equal(Object.keys(JSON.parse(values["windowOpacities"])).length, 6, { message: "every window is in the one message" });
            Assert.equal(JSON.parse(values["parkedPositions"])["x"][0], 3, { message: "parked is the last value" });

            // a change and its undo within one update: the effect has nothing to learn
            world.do(() => {
                setWindowOpacity(String(clients[0].internalId), 0.9);
                setWindowOpacity(String(clients[0].internalId), 0.5);
            });
            Assert.equal(sent["windowOpacities"], 1, { message: "a change undone in the same update is not sent" });

            world.do(() => setWindowOpacity(String(clients[0].internalId), 0.7));
            Assert.equal(sent["windowOpacities"], 2, { message: "a real change is sent" });
            Assert.equal(JSON.parse(values["windowOpacities"])[String(clients[0].internalId)], 0.7);
        });
    });

    tests.register("Effect channels: a setter outside an update is sent by the timer", 1, () => {
        const config = getDefaultConfig();
        const { workspaceMock } = init(config);
        workspaceMock.createClients(1);
        withChannels((sent, values) => {
            setVisualPosition("w", [10, 20]);
            setWindowUrgent("w", true);
            Assert.equal(total(sent), 0, { message: "held until the end of the turn" });
            MockQmlTimer.flush();
            Assert.equal(sent["visualPositions"], 1);
            Assert.equal(sent["urgentWindows"], 1);
            Assert.equal(values["urgentWindows"], '["w"]');
            setVisualPosition("w", null);
            MockQmlTimer.flush();
            Assert.equal(sent["visualPositions"], 2, { message: "removing is sent too" });
            Assert.equal(values["visualPositions"], "{}");
        });
    });

    tests.register("Effect channels: tab groups of all desktops are sent once per update", 1, () => {
        const config = getDefaultConfig();
        config.tabbedColumnsByDefault = true;
        const { qtMock, workspaceMock, world } = init(config);
        for (let d = 0; d < 3; d++) {
            workspaceMock.createDesktop(workspaceMock.desktops.length, "Desktop " + (workspaceMock.desktops.length + 1));
        }
        const [a, b] = workspaceMock.createClientsWithWidths(300, 300);
        workspaceMock.activeWindow = a;
        withChannels((sent, values) => {
            qtMock.fireShortcut("window-consume-or-expel-right");
            MockQmlTimer.flush();
            const before = sent["tabGroups"];
            Assert.assert(before >= 1, { message: "the tab group is sent" });
            world.do(() => {});
            world.do(() => {});
            Assert.equal(sent["tabGroups"], before, { message: "unchanged groups are not sent again" });
            Assert.assert(JSON.parse(values["tabGroups"]).length === 1);
        });
    });
}
