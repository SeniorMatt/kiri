// Makes the settings page of the KDE Store version from the full one:   node tools/store-config-ui.mjs IN.ui OUT.ui
//
// The store download is only the script, it has no compiled effects. A setting that does nothing without them must not be
// shown there. tools/gen_config_ui.py marks the rows of those settings (EFFECT_ONLY) with the dynamic property
// kiriEffectOnly on their widgets; this removes every marked row, then the group boxes and tabs that are left without a
// setting, the connections to removed widgets, and puts a notice with the link to the full version at the top.
// The full page (package/contents/ui/config.ui) is not changed by this.
import { readFileSync, writeFileSync } from "node:fs";

const MARK = "kiriEffectOnly";
const RELEASES = "https://github.com/SeniorMatt/kiri/releases";
const NOTICE = "This is the KDE Store version of Kiri, the script without its compiled effects. Settings that need "
    + "the effects (animations, shadows, rounded corners, the overview and a few more) are hidden. "
    + `The full version has them all: <a href="${RELEASES}">${RELEASES}</a>`;

// a small parser for the .ui files: elements with raw attributes, children and raw text (escapes stay as they are)
function parse(text) {
    const root = { tag: "#root", attrs: "", children: [] };
    const stack = [root];
    for (const token of text.match(/<[^>]*>|[^<]+/g) ?? []) {
        const top = stack[stack.length - 1];
        if (token.startsWith("<?") || token.startsWith("<!")) {
            top.children.push({ raw: token });
        } else if (token.startsWith("</")) {
            stack.pop();
        } else if (token.startsWith("<")) {
            const m = /^<([^\s/>]+)([^>]*?)(\/?)>$/.exec(token);
            const node = { tag: m[1], attrs: m[2], children: [] };
            top.children.push(node);
            if (m[3] === "") {
                stack.push(node);
            } else {
                node.selfClosed = true;
            }
        } else {
            top.children.push({ raw: token });
        }
    }
    return root;
}

function serialize(node) {
    if (node.raw !== undefined) {
        return node.raw;
    }
    if (node.tag === "#root") {
        return node.children.map(serialize).join("");
    }
    if (node.selfClosed) {
        return `<${node.tag}${node.attrs}/>`;
    }
    return `<${node.tag}${node.attrs}>${node.children.map(serialize).join("")}</${node.tag}>`;
}

const elements = (node) => node.children.filter((c) => c.tag !== undefined);
const attr = (node, name) => new RegExp(`\\b${name}="([^"]*)"`).exec(node.attrs)?.[1];
const text = (node) => node.children.map((c) => c.raw ?? text(c)).join("");

function walk(node, visit) {
    visit(node);
    for (const child of elements(node)) {
        walk(child, visit);
    }
}

function find(node, test) {
    let found = null;
    walk(node, (n) => { if (found === null && test(n)) { found = n; } });
    return found;
}

function hasKcfg(node) {
    return find(node, (n) => n.tag === "widget" && (attr(n, "name") ?? "").startsWith("kcfg_")) !== null;
}

// the widget that an <item> holds, if it has the mark as one of its own properties
function marked(item) {
    const widget = elements(item).find((c) => c.tag === "widget");
    return widget !== undefined && elements(widget).some((p) => p.tag === "property" && attr(p, "name") === MARK);
}

// drops the marked rows of a form layout, the rows after them move up
function dropRows(layout) {
    const items = elements(layout).filter((c) => c.tag === "item");
    const gone = new Set(items.filter(marked).map((i) => attr(i, "row")));
    if (gone.size === 0) {
        return;
    }
    const kept = [...new Set(items.map((i) => attr(i, "row")))].filter((r) => !gone.has(r));
    for (const item of items) {
        const row = attr(item, "row");
        if (gone.has(row)) {
            layout.children.splice(layout.children.indexOf(item), 1);
        } else {
            item.attrs = item.attrs.replace(/\brow="\d+"/, `row="${kept.indexOf(row)}"`);
        }
    }
}

function removeWhere(root, test) {
    walk(root, (n) => {
        if (n.children === undefined) {
            return;
        }
        n.children = n.children.filter((c) => !test(c));
    });
}

const [input, output] = process.argv.slice(2);
const doc = parse(readFileSync(input, "utf8"));

walk(doc, (n) => {
    if (n.tag === "layout" && attr(n, "class") === "QFormLayout") {
        dropRows(n);
    }
});

// a group box with no setting left, then a tab (Shortcuts has none of the marks, its rows are all kept)
removeWhere(doc, (c) => c.tag === "item" && elements(c).some((w) => w.tag === "widget" && attr(w, "class") === "QGroupBox" && !hasKcfg(w)));
removeWhere(doc, (c) => c.tag === "widget" && (attr(c, "name") ?? "").startsWith("tab_") && !hasKcfg(c));

// connections to widgets that are gone (the insert hint's accent check box greys out its color)
const names = new Set();
walk(doc, (n) => { if (n.tag === "widget" && attr(n, "name") !== undefined) { names.add(attr(n, "name")); } });
const connections = find(doc, (n) => n.tag === "connections");
if (connections !== null) {
    connections.children = connections.children.filter((c) => {
        if (c.tag !== "connection") {
            return true;
        }
        const ends = elements(c).filter((e) => e.tag === "sender" || e.tag === "receiver").map(text);
        return ends.every((e) => names.has(e));
    });
}

const main = find(doc, (n) => n.tag === "layout" && attr(n, "name") === "layout_main");
const label = parse(
    '<item><widget class="QLabel" name="label_storeNotice">'
    + `<property name="text"><string>${NOTICE.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")}</string></property>`
    + '<property name="textFormat"><enum>Qt::RichText</enum></property>'
    + '<property name="wordWrap"><bool>true</bool></property>'
    + '<property name="openExternalLinks"><bool>true</bool></property>'
    + "</widget></item>").children[0];
main.children.unshift(label);

writeFileSync(output, serialize(doc));
