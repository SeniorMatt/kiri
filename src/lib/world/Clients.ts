namespace Clients {
    const prohibitedClasses = [
        "ksmserver-logout-greeter",
        "xwaylandvideobridge",
    ];

    export function isProhibitedClass(kwinClient: KwinClient) {
        return prohibitedClasses.includes(kwinClient.resourceClass);
    }

    // Plasma's own windows (notifications, OSDs, KRunner, the launcher and other popups) put themselves where they
    // belong, e.g. next to the panel, and the default window rules make them float, so Kiri must not move them.
    // So are windows hidden from the task bar (drop-down terminals like Yakuake): they sit where they chose.
    export function placesItself(kwinClient: KwinClient) {
        return !(kwinClient.normalWindow || kwinClient.dialog) || !kwinClient.moveable || kwinClient.skipTaskbar ||
            /^(org\.kde\.)?(plasmashell|krunner|yakuake)$/.test(kwinClient.resourceClass);
    }

    // Plasma's shell and other transient UI (panels and their popups, the launcher, KRunner, notifications, OSDs, menus,
    // tooltips, the desktop, the lock screen): it keeps the keyboard focus, but the pointer never warps to it and it
    // does not scroll the strip. Only windows that are not apps, never a window that cannot be moved (a full-screen app).
    export function isShellUi(kwinClient: KwinClient) {
        return kwinClient.dock || kwinClient.desktopWindow || kwinClient.popupWindow || kwinClient.appletPopup ||
            !(kwinClient.normalWindow || kwinClient.dialog) ||
            /^(org\.kde\.)?(plasmashell|krunner|kscreenlocker_greet)$/.test(kwinClient.resourceClass) ||
            isProhibitedClass(kwinClient);
    }

    export function canTileEver(kwinClient: KwinClient) {
        // full-screen windows may become shapeable after exiting full-screen mode
        const shapeable = (kwinClient.moveable && kwinClient.resizeable) || kwinClient.fullScreen;
        return shapeable &&
            !kwinClient.popupWindow &&
            !prohibitedClasses.includes(kwinClient.resourceClass);
    }

    export function canTileNow(kwinClient: KwinClient) {
        return canTileEver(kwinClient) &&
            !kwinClient.minimized &&
            kwinClient.desktops.length === 1 &&
            kwinClient.activities.length === 1;
    }

    export function makeTileable(kwinClient: KwinClient) {
        if (kwinClient.minimized) {
            kwinClient.minimized = false;
        }
        if (kwinClient.desktops.length !== 1) {
            kwinClient.desktops = [currentDesktopOn(kwinClient.output)];
        }
        if (kwinClient.activities.length !== 1) {
            kwinClient.activities = [Workspace.currentActivity];
        }
    }

    export function getKwinDesktopApprox(kwinClient: KwinClient) {
        switch (kwinClient.desktops.length) {
        case 0:
            return currentDesktopOn(kwinClient.output);
        case 1:
            return kwinClient.desktops[0];
        default:
            if (kwinClient.desktops.includes(currentDesktopOn(kwinClient.output))) {
                return currentDesktopOn(kwinClient.output);
            } else {
                return kwinClient.desktops[0];
            }
        }
    }

    export function isFullScreenGeometry(kwinClient: KwinClient) {
        const fullScreenArea = Workspace.clientArea(ClientAreaOption.FullScreenArea, kwinClient.output, getKwinDesktopApprox(kwinClient));
        return kwinClient.clientGeometry.width.round() >= fullScreenArea.width &&
            kwinClient.clientGeometry.height.round() >= fullScreenArea.height;
    }

    // right after a window leaves full-screen mode its frame still covers the screen, but the title bar is back,
    // so `isFullScreenGeometry` is already false: such a frame is KWin's, not the size the window wants to tile at
    export function isFrameFullScreenSize(kwinClient: KwinClient) {
        const fullScreenArea = Workspace.clientArea(ClientAreaOption.FullScreenArea, kwinClient.output, getKwinDesktopApprox(kwinClient));
        return kwinClient.frameGeometry.width.round() >= fullScreenArea.width &&
            kwinClient.frameGeometry.height.round() >= fullScreenArea.height;
    }

    export function isOnVirtualDesktop(kwinClient: KwinClient, kwinDesktop: KwinDesktop) {
        return kwinClient.desktops.length === 0 || kwinClient.desktops.includes(kwinDesktop);
    }

    export function isOnOneOfVirtualDesktops(kwinClient: KwinClient, kwinDesktops: KwinDesktop[]) {
        return kwinClient.desktops.length === 0 || kwinClient.desktops.some(d => kwinDesktops.includes(d));
    }
}
