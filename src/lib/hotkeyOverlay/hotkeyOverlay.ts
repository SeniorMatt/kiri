// The hotkey overlay (like niri's "Important Hotkeys"): what it lists, read live from kglobalaccel so keys changed in
// Plasma's Shortcuts settings show at once. HotkeyOverlay.qml draws it; the lists, the filter and the key names are
// made here so they can be tested.

interface HotkeyEntry {
    // Kiri's action name, or "component/action" for other components
    id: string;
    label: string;
    // one list of key names per key, e.g. [["Meta", "Shift", "H"]]; empty when not bound
    keys: string[][];
    // Kiri's own action (opens Kiri's settings on it); false for other components
    kiri: boolean;
    // the .desktop file of an application (its icon is looked up there), else ""
    desktopFile: string;
    // kglobalaccel's component: System Settings' Shortcuts page opens on it for actions not Kiri's
    component: string;
}

interface HotkeySection {
    title: string;
    entries: HotkeyEntry[];
}

interface HotkeyModel {
    important: HotkeySection[];
    all: HotkeySection[];
}

// kglobalaccel's KGlobalShortcutInfo as the D-Bus bridge hands it over: (uniqueName, friendlyName, componentUnique,
// componentFriendly, contextUnique, contextFriendly, keys, defaultKeys)
type ShortcutInfo = any[];

namespace HotkeyOverlay {
    const MODE_SECTION = "Overview & mode";

    // niri's list (src/ui/hotkey_overlay.rs), in Kiri's words, grouped; the screenshot and spawn binds of niri's list
    // are the Applications section here
    const IMPORTANT: [string, [string, string][]][] = [
        ["Focus", [
            ["focus-left", "Focus column on the left"],
            ["focus-right", "Focus column on the right"],
            ["focus-up", "Focus window above"],
            ["focus-down", "Focus window below"],
            ["window-switch-focus-floating-tiling", "Switch focus between floating and tiled"],
        ]],
        ["Move", [
            ["column-move-left", "Move column left"],
            ["column-move-right", "Move column right"],
            ["window-move-up", "Move window up"],
            ["window-move-down", "Move window down"],
            ["window-consume-or-expel-left", "Consume or expel window left"],
            ["window-consume-or-expel-right", "Consume or expel window right"],
        ]],
        ["Columns & sizes", [
            ["cycle-preset-widths", "Switch preset column widths"],
            ["column-width-maximize", "Maximize column"],
            ["window-toggle-fullscreen", "Toggle full screen"],
            ["column-toggle-tabbed", "Toggle tabbed column"],
            ["window-toggle-floating", "Move window between floating and tiled"],
            ["window-close", "Close focused window"],
        ]],
        ["Desktops", [
            ["desktop-next", "Switch to next desktop"],
            ["desktop-previous", "Switch to previous desktop"],
            ["column-move-to-next-desktop", "Move column to next desktop"],
            ["column-move-to-previous-desktop", "Move column to previous desktop"],
        ]],
        [MODE_SECTION, [
            ["overview", "Open the overview"],
            ["show-hotkey-overlay", "Show important hotkeys"],
            ["settings-toggle", "Open Kiri settings"],
        ]],
    ];

    // the order of the Shortcuts tab of Kiri's settings (tools/gen_config_ui.py SHORTCUT_GROUPS)
    const KIRI_GROUPS = ["Focus", "Move", "Column", "Width", "Height", "Window", "Scroll", "Desktop", "Screen", "Overview"];

    const MODIFIERS: [number, string][] = [
        [0x10000000, "Meta"],
        [0x04000000, "Ctrl"],
        [0x08000000, "Alt"],
        [0x02000000, "Shift"],
        [0x20000000, "Num"],
    ];
    const MODIFIER_MASK = 0xfe000000;

    // Qt::Key names as Plasma's settings show them, for the keys that are not a character
    const KEY_NAMES: Record<number, string> = {
        0x01000000: "Esc", 0x01000001: "Tab", 0x01000002: "Tab", 0x01000003: "Backspace", 0x01000004: "Enter",
        0x01000005: "Enter", 0x01000006: "Ins", 0x01000007: "Del", 0x01000008: "Pause", 0x01000009: "Print",
        0x0100000a: "SysReq", 0x01000010: "Home", 0x01000011: "End", 0x01000012: "Left", 0x01000013: "Up",
        0x01000014: "Right", 0x01000015: "Down", 0x01000016: "PgUp", 0x01000017: "PgDown", 0x01000020: "Shift",
        0x01000021: "Ctrl", 0x01000022: "Meta", 0x01000023: "Alt", 0x01000024: "CapsLock", 0x01000025: "NumLock",
        0x01000026: "ScrollLock", 0x01000055: "Menu", 0x01000058: "Help", 0x01000061: "Back", 0x01000062: "Forward",
        0x01000063: "Stop", 0x01000064: "Refresh", 0x01000070: "Volume Down", 0x01000071: "Volume Mute",
        0x01000072: "Volume Up", 0x01000080: "Media Play", 0x01000081: "Media Stop", 0x01000082: "Media Previous",
        0x01000083: "Media Next", 0x01000085: "Media Pause", 0x01000086: "Play/Pause", 0x01000090: "Home Page",
        0x01000091: "Favorites", 0x01000092: "Search", 0x010000a0: "Mail", 0x010000a1: "Media", 0x010000a2: "Launch (0)",
        0x010000a3: "Launch (1)", 0x010000b2: "Brightness Up", 0x010000b3: "Brightness Down",
        0x010000b4: "Keyboard Light On/Off", 0x010000b5: "Keyboard Brightness Up", 0x010000b6: "Keyboard Brightness Down",
        0x010000b7: "Power Off", 0x010000b9: "Eject", 0x010000bb: "WWW", 0x010000cb: "Calculator", 0x010000ce: "Close",
        0x010000cf: "Copy", 0x010000d0: "Cut", 0x010000d1: "Display", 0x010000d5: "Explorer", 0x010000e2: "Paste",
        0x010000e3: "Phone", 0x010000e4: "Calendar", 0x010000ea: "Save", 0x010000f0: "Terminal", 0x010000f1: "Tools",
        0x010000f6: "Zoom In", 0x010000f7: "Zoom Out", 0x010000f9: "Messenger", 0x010000fe: "Battery",
        0x010000ff: "Bluetooth", 0x01000100: "WLAN", 0x01000108: "Hibernate", 0x0100010c: "Suspend",
        0x01000110: "Touchpad Toggle", 0x01000111: "Touchpad On", 0x01000112: "Touchpad Off", 0x01000113: "Microphone Mute",
        0x01000121: "Open", 0x01000122: "Find", 0x01000123: "Undo", 0x01000124: "Redo", 0x01020004: "Sleep",
        0x20: "Space",
    };

    // one key code as the names of its parts: 0x12000048 -> ["Meta", "Shift", "H"]
    export function keyParts(code: number): string[] {
        const parts = MODIFIERS.filter(([mask]) => (code & mask) !== 0).map(([, name]) => name);
        const key = code & ~MODIFIER_MASK;
        if (key >= 0x01000030 && key <= 0x01000052) {
            parts.push("F" + (key - 0x01000030 + 1));
        } else if (KEY_NAMES[key] !== undefined) {
            parts.push(KEY_NAMES[key]);
        } else if (key > 0x20 && key < 0x110000 && key < 0x01000000) {
            parts.push(String.fromCodePoint(key).toUpperCase());
        } else {
            parts.push("0x" + key.toString(16));
        }
        return parts;
    }

    // a key bound in both spellings (Kiri registers "Meta+?" next to "Meta+Shift+/", see shiftedSymbolVariant) is
    // one key to the user: the spelling of the keycap is kept
    export function displayKeys(codes: number[]): string[][] {
        const variants = new Set(codes.map(code => shiftedSymbolVariant(code)).filter(code => code !== undefined));
        const unique = codes.filter((code, i) => codes.indexOf(code) === i && !variants.has(code));
        return unique.map(keyParts);
    }

    function infoKeys(info: ShortcutInfo) {
        return plainKeys(info[6]);
    }

    function capitalized(text: string) {
        return text.substring(0, 1).toUpperCase() + text.substring(1);
    }

    function byLabel(a: HotkeyEntry, b: HotkeyEntry) {
        return a.label.localeCompare(b.label);
    }

    function isApplication(componentUnique: string) {
        return componentUnique.endsWith(".desktop");
    }

    // kiri-mode's .desktop file: its shortcut switches between Kiri and Plasma, so it goes with the modes
    const MODE_DESKTOP_FILE = "kiri-mode.desktop";

    // `kiri`: the infos of Kiri's component; `others`: the infos of every other component, one list per component.
    // Keys of other components that Kiri also has are left out: Kiri switched those actions off while it runs.
    export function buildModel(kiri: ShortcutInfo[], others: ShortcutInfo[][], hideNotBound: boolean): HotkeyModel {
        const kiriByName = new Map<string, ShortcutInfo>();
        const kiriKeys = new Set<number>();
        for (const info of kiri) {
            kiriByName.set(String(info[0]), info);
            infoKeys(info).forEach(key => kiriKeys.add(key));
        }
        const kiriEntry = (name: string, label: string): HotkeyEntry => {
            const info = kiriByName.get(name);
            return { id: name, label: label, keys: displayKeys(info === undefined ? [] : infoKeys(info)), kiri: true, desktopFile: "", component: KGlobalAccel.component };
        };
        const shown = (entry: HotkeyEntry) => !hideNotBound || entry.keys.length > 0;

        const important: HotkeySection[] = IMPORTANT
            .map(([title, actions]) => ({ title: title, entries: actions.map(([name, label]) => kiriEntry(name, label)).filter(shown) }));

        const applications: HotkeyEntry[] = [];
        const modes: HotkeyEntry[] = [];
        const otherSections: HotkeySection[] = [];
        for (const infos of others) {
            const entries: HotkeyEntry[] = [];
            let title = "";
            for (const info of infos) {
                const componentUnique = String(info[2]);
                if (componentUnique === KGlobalAccel.component) {
                    continue;
                }
                title = String(info[3]) || componentUnique;
                const keys = infoKeys(info).filter(key => !kiriKeys.has(key));
                if (keys.length === 0) {
                    continue;
                }
                const actionUnique = String(info[0]);
                const app = isApplication(componentUnique);
                // "_launch" is the "start the program" action kglobalaccel gives every application
                const label = app && actionUnique === "_launch" ? title : String(info[1]) || actionUnique;
                const entry = {
                    id: componentUnique + "/" + actionUnique,
                    label: label,
                    keys: displayKeys(keys),
                    kiri: false,
                    desktopFile: app ? componentUnique : "",
                    component: componentUnique,
                };
                entries.push(entry);
                // only starting a program: an application's other actions (capture modes and such) are in the full list
                if (app && actionUnique === "_launch") {
                    if (componentUnique === MODE_DESKTOP_FILE) {
                        modes.push(entry);
                    } else {
                        applications.push(entry);
                    }
                }
            }
            if (entries.length > 0) {
                otherSections.push({ title: title, entries: entries.sort(byLabel) });
            }
        }
        important.find(section => section.title === MODE_SECTION)?.entries.push(...modes);
        if (applications.length > 0) {
            important.push({ title: "Applications", entries: applications.sort(byLabel) });
        }

        const kiriGroups = new Map<string, HotkeyEntry[]>();
        for (const info of kiri) {
            const description = String(info[1]);
            const colon = description.indexOf(": ");
            const group = colon < 0 ? "Other" : description.substring(0, colon);
            if (group === "Kiri internal") {
                continue;
            }
            const entry = kiriEntry(String(info[0]), capitalized(colon < 0 ? description : description.substring(colon + 2)));
            if (!shown(entry)) {
                continue;
            }
            if (!kiriGroups.has(group)) {
                kiriGroups.set(group, []);
            }
            kiriGroups.get(group)!.push(entry);
        }
        const groupOrder = (group: string) => {
            const index = KIRI_GROUPS.indexOf(group);
            return index >= 0 ? index : group === "Other" ? KIRI_GROUPS.length + 1 : KIRI_GROUPS.length;
        };
        const kiriSections = Array.from(kiriGroups.entries())
            // no destructured parameters here: QML's JavaScript engine sorts wrongly with them
            .sort((a, b) => groupOrder(a[0]) - groupOrder(b[0]) || a[0].localeCompare(b[0]))
            .map(([group, entries]) => ({ title: "Kiri: " + group, entries: entries.sort(byLabel) }));
        otherSections.sort((a, b) => a.title.localeCompare(b.title));

        return {
            important: important.filter(section => section.entries.length > 0),
            all: kiriSections.concat(otherSections),
        };
    }

    export function keyText(keys: string[]) {
        return keys.join("+");
    }

    // like KRunner: every word typed must be found in the action's name, its section or one of its keys
    // ("meta h", "close", "Shift+/")
    export function filter(sections: HotkeySection[], query: string): HotkeySection[] {
        const words = query.toLowerCase().split(/\s+/).filter(word => word !== "");
        if (words.length === 0) {
            return sections;
        }
        const result: HotkeySection[] = [];
        for (const section of sections) {
            const entries = section.entries.filter(entry => {
                const text = [section.title, entry.label, ...entry.keys.map(keyText), entry.keys.length === 0 ? "not bound" : ""]
                    .join(" ").toLowerCase();
                return words.every(word => text.includes(word));
            });
            if (entries.length > 0) {
                result.push({ title: section.title, entries: entries });
            }
        }
        return result;
    }

    // the sections spread over `count` columns of about the same height, in order (a section is not split)
    export function columns(sections: HotkeySection[], count: number): HotkeySection[][] {
        const height = (section: HotkeySection) => section.entries.length + 2; // the title counts as about two rows
        const total = sections.reduce((sum, section) => sum + height(section), 0);
        const result: HotkeySection[][] = [];
        let column: HotkeySection[] = [];
        let used = 0;
        let left = total;
        for (const section of sections) {
            const columnsLeft = count - result.length;
            const target = left / columnsLeft;
            // start a new column when this section would make the column taller than its share, unless it is empty
            if (column.length > 0 && columnsLeft > 1 && used + height(section) / 2 > target) {
                result.push(column);
                left -= used;
                column = [];
                used = 0;
            }
            column.push(section);
            used += height(section);
        }
        if (column.length > 0) {
            result.push(column);
        }
        return result;
    }

    // D-Bus replies come as list-like objects (not JS arrays) of {value} wrappers, depending on the type: plain values
    export function plainValue(value: any): any {
        if (value === null || typeof value !== "object") {
            return value;
        }
        if (typeof value.length === "number") {
            return Array.from(value as ArrayLike<any>, plainValue);
        }
        if ("value" in value) {
            return plainValue(value.value);
        }
        return value;
    }

    // reads Kiri's and every other component's shortcuts from kglobalaccel; `done` gets the model (never fails: a
    // component that does not answer is left out)
    export function collect(hideNotBound: boolean, done: (model: HotkeyModel) => void) {
        const call = (path: string, member: string, resolve: (value: any) => void) =>
            kglobalaccel.call(path, member === "allComponents" ? "org.kde.KGlobalAccel" : KGlobalAccel.componentIface, member, [], [], resolve);
        call(KGlobalAccel.path, "allComponents", (paths: any) => {
            const list = plainValue(paths);
            const componentPaths: string[] = Array.isArray(list) ? list.map(String) : [];
            const kiriPath = "/component/" + KGlobalAccel.component;
            if (!componentPaths.includes(kiriPath)) {
                componentPaths.push(kiriPath);
            }
            const replies = new Map<string, ShortcutInfo[]>();
            let pending = componentPaths.length;
            for (const path of componentPaths) {
                call(path, "allShortcutInfos", (infos: any) => {
                    const list = plainValue(infos);
                    replies.set(path, Array.isArray(list) ? list.filter(Array.isArray) : []);
                    pending--;
                    if (pending > 0) {
                        return;
                    }
                    const others = componentPaths.filter(other => other !== kiriPath).map(other => replies.get(other)!);
                    done(buildModel(replies.get(kiriPath)!, others, hideNotBound));
                });
            }
        });
    }

    // Shown at the start of the script: the very first time, and every time while "Show at startup" is on. The
    // overlay's own check box (stored in Kiri's state file, as the script cannot write kwinrc) wins over the
    // setting hotkeyOverlaySkipAtStartup until that setting is changed: `base` is what the setting was when the
    // box was clicked.
    export interface StartupState {
        shown: boolean;
        // "true"/"false" from the check box, "" if never clicked
        override: string;
        base: string;
    }

    export function showAtStartup(skipSetting: boolean, state: StartupState) {
        if (state.override !== "" && state.base === String(skipSetting)) {
            return state.override === "true";
        }
        return !skipSetting;
    }

    export function showNow(skipSetting: boolean, state: StartupState) {
        return !state.shown || showAtStartup(skipSetting, state);
    }
}
