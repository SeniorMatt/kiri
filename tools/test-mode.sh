#!/bin/sh
# Test of install.sh, kiri-mode and uninstall.sh against a nested kwin_wayland --virtual with a throwaway HOME.
# Run it inside a container that has KWin, cmake and the KWin headers, with the repository copied to /m:
#   podman cp . ksr-kdelinux:/m; podman exec ksr-kdelinux sh /m/tools/test-mode.sh [/m]
repo=${1:-/m}
[ -n "$KIRI_TEST_INNER" ] || exec env KIRI_TEST_INNER=1 dbus-run-session sh "$0" "$@"
export XDG_RUNTIME_DIR=/tmp/xdg-kiri-mode HOME=/tmp/kiri-mode-home
export KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 QT_QPA_PLATFORM=offscreen
export PATH=$HOME/.local/bin:/usr/sbin:/usr/bin:/bin
rm -rf "$XDG_RUNTIME_DIR" "$HOME"
mkdir -p "$XDG_RUNTIME_DIR" "$HOME/.config"
chmod 700 "$XDG_RUNTIME_DIR"
fail=0
check() { # description condition-command...
    desc=$1; shift
    if "$@" >/dev/null 2>"$HOME/chk.err"; then echo "ok   $desc"; else echo "FAIL $desc $(tail -3 "$HOME/chk.err")"; fail=$((fail + 1)); fi
}
rk() { kreadconfig6 --file kwinrc --group "$1" --key "$2"; }
loaded() { qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded "$1"; }
is_loaded() { [ "$(loaded "$1")" = true ]; }
not_loaded() { [ "$(loaded "$1")" != true ]; }
script_on() { [ "$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.isScriptLoaded kiri)" = true ]; }
script_off() { ! script_on; }
eq() { [ "$1" = "$2" ] || { echo "   got [$1] want [$2]" >&2; false; }; }
diff_show() { diff "$@" >&2; }
dump() { for g in Plugins Windows Desktops; do awk -v g="[$g]" '/^\[/ { on = ($0 == g) } on && NF && !/^Id_/' "$HOME/.config/kwinrc" | sort; done; }
# KWin's live options (what edge tiling and snapping really use), read by a script that calls a D-Bus method nobody serves
live_opts() {
    cat >"$HOME/opts.js" <<'JS'
callDBus("org.kiri.Probe", "/p", "org.kiri.Probe", "report", "OPT tiling=" + options.electricBorderTiling + " max=" + options.electricBorderMaximize + " border=" + options.borderSnapZone + " win=" + options.windowSnapZone + " center=" + options.centerSnapZone);
callDBus("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting", "unloadScript", "kiri-optprobe");
JS
    timeout 6 dbus-monitor "interface='org.kiri.Probe'" >"$HOME/opts.out" 2>&1 &
    sleep 1
    qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript kiri-optprobe >/dev/null 2>&1
    _id=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$HOME/opts.js" kiri-optprobe)
    qdbus6 org.kde.KWin /Scripting/Script$_id org.kde.kwin.Script.run >/dev/null
    sleep 1.5
    grep -o 'OPT.*' "$HOME/opts.out" | tr -d '"' | tail -1
    wait
}
wait_effect() { for _ in $(seq 1 30); do is_loaded "$1" && return 0; sleep 0.5; done; return 1; }

# the user's Plasma settings before Kiri: wrap-around on, focus under mouse, fade chosen, one row of three desktops
w() { kwriteconfig6 --file kwinrc --group "$1" --key "$2" "$3"; }
w Windows FocusPolicy FocusUnderMouse; w Windows RollOverDesktops true
w Desktops Number 3; w Desktops Rows 1; w Plugins fadeEnabled true
w Windows BorderSnapZone 15; w Script-kiri focusFollowsMouse true
dump >"$HOME/before.txt"

start_kwin() {
    kwin_wayland --virtual --no-lockscreen --width 1280 --height 720 >"$HOME/kwin.log" 2>&1 &
    echo $! >"$HOME/kwin.pid"
    for _ in $(seq 1 40); do qdbus6 org.kde.KWin /KWin org.kde.KWin.supportInformation >/dev/null 2>&1 && break; sleep 0.5; done
    sleep 3
}
stop_kwin() { kill "$(cat "$HOME/kwin.pid")" 2>/dev/null; sleep 2; }
# the new login install.sh asks for: Plasma's env script sets QT_PLUGIN_PATH to the effects under ~/.local, then KWin starts again
relogin() { envsh=$HOME/.config/plasma-workspace/env/kiri.sh; [ -f "$envsh" ] && . "$envsh"; stop_kwin; start_kwin; }


start_kwin
echo "-- install"
(cd "$repo" && sh tools/install.sh </dev/null >"$HOME/install.log" 2>&1); tail -3 "$HOME/install.log"
relogin
sleep 3
check "install: kiri-mode installed" test -x "$HOME/.local/bin/kiri-mode"
check "install: ~/.local/bin in the session PATH" grep -qx "PATH=$HOME/.local/bin\${PATH:+:\$PATH}" "$HOME/.config/environment.d/kiri-path.conf"
check "install: PATH env script adds ~/.local/bin once" eq "$(PATH=/usr/bin:$HOME/.local/bin sh -c ". $HOME/.config/plasma-workspace/env/kiri-path.sh; echo \$PATH")$(PATH=/usr/bin sh -c ". $HOME/.config/plasma-workspace/env/kiri-path.sh; echo \$PATH")" "/usr/bin:$HOME/.local/bin$HOME/.local/bin:/usr/bin"
check "install: automatic updates on by default" test ! -e "$HOME/.local/share/kiri/updates-off"
check "install: desktop file has the shortcut" grep -q "X-KDE-Shortcuts=Meta+Ctrl+Shift+K" "$HOME/.local/share/applications/kiri-mode.desktop"
check "install: kwinrc does not switch Plasma effects off" eq "$(rk Plugins fadeEnabled)$(rk Plugins slideEnabled)" true
check "install: kiri effects not enabled in kwinrc" eq "$(rk Plugins kiri_motionEnabled)" ""

rc_is() { want=$1; shift; "$@" >/dev/null 2>&1; [ $? = "$want" ]; }
stdout_has() { pat=$1; shift; "$@" 2>/dev/null | grep -q -- "$pat"; }
stderr_has() { pat=$1; shift; "$@" 2>&1 >/dev/null | grep -q -- "$pat"; }
stderr_empty() { [ -z "$("$@" 2>&1 >/dev/null)" ]; }
echo "-- command line of the three tools: help, version, errors, completions, man pages"
for t in kiri-mode kiri-update niri2kiri; do
    check "$t: -h exits 0 and prints Usage on stdout" sh -c "$t -h | grep -q '^Usage: $t'"
    check "$t: --help exits 0, stdout only" rc_is 0 "$t" --help
    check "$t: --help prints nothing on stderr" stderr_empty "$t" --help
    check "$t: --help has the man-style sections" sh -c "$t --help | grep -q '^Examples:' && $t --help | grep -q '^Exit status:' && $t --help | grep -q '^See also:'"
    check "$t: --help fits 80 columns" sh -c "$t --help | awk 'length > 80 { bad = 1 } END { exit bad }'"
    check "$t: -V prints '$t VERSION'" sh -c "$t -V | grep -q '^$t [0-9]'"
    check "$t: --version exits 0" rc_is 0 "$t" --version
    check "$t: unknown option exits 2" rc_is 2 "$t" --foo
    check "$t: unknown option message" stderr_has "^$t: unknown option '--foo'" "$t" --foo
    check "$t: unknown option gives the Try line" stderr_has "^Try '$t --help' for more information" "$t" --foo
    check "$t: nothing on stdout for an error" sh -c "[ -z \"\$($t --foo 2>/dev/null)\" ]"
done
for t in kiri-mode kiri-update; do
    check "$t: no command exits 2" rc_is 2 "$t"
    check "$t: unknown command exits 2" rc_is 2 "$t" frobnicate
    check "$t: unknown command message" stderr_has "unknown command 'frobnicate'" "$t" frobnicate
    check "$t: help exits 0" rc_is 0 "$t" help
    check "$t: help COMMAND exits 0" sh -c "$t help status | grep -q '^Usage: $t .*status'"
    check "$t: COMMAND --help exits 0" sh -c "$t status --help | grep -q '^Usage: $t .*status'"
    check "$t: help with an unknown command exits 2" rc_is 2 "$t" help frobnicate
    check "$t: --color without value exits 2" rc_is 2 "$t" status --color
    check "$t: --color=bogus exits 2" rc_is 2 "$t" --color=bogus status
    check "$t: -- ends the options" rc_is 2 "$t" -- --help
    check "$t: --color=never has no escape codes" sh -c "[ -z \"\$($t --color=never --help | grep -c \"\$(printf '\\033')\" | grep -v '^0$')\" ]"
    check "$t: --color=always bolds the headings" sh -c "$t --color=always --help | grep -q \"\$(printf '\\033')\\[1mUsage:\""
    check "$t: NO_COLOR keeps --color=auto plain" sh -c "NO_COLOR=1 $t --color=auto --help | grep -vq \"\$(printf '\\033')\""
    check "$t: completion needs a shell (exit 2)" rc_is 2 "$t" completion
    check "$t: completion rejects an unknown shell (exit 2)" rc_is 2 "$t" completion tcsh
done
for t in kiri-update; do
    for c in check install kwin enable disable status log completion help; do
        check "$t: $c --help exits 0" sh -c "$t $c --help | grep -q '^Usage: $t'"
    done
done
for c in kiri plasma toggle status completion help; do
    check "kiri-mode: $c --help exits 0" sh -c "kiri-mode $c --help | grep -q '^Usage: kiri-mode'"
done
check "kiri-mode: options after the command (status --no-osd -q)" rc_is 0 sh -c "kiri-mode status --no-osd -q || [ \$? = 3 ]"
check "kiri-update: -y rejected for status (exit 2)" rc_is 2 kiri-update -y status
check "kiri-update: --force rejected for check (exit 2)" rc_is 2 kiri-update check --force
check "kiri-update: log -n needs a number (exit 2)" rc_is 2 kiri-update log -n abc
check "kiri-update: old spelling 'on' still works" rc_is 0 kiri-update on
check "kiri-update: old spelling 'off' still works" rc_is 0 kiri-update off
check "kiri-update: 'enable' works" rc_is 0 kiri-update enable
check "kiri-update: status exits 0" rc_is 0 kiri-update status
check "kiri-update: status --json is valid JSON" sh -c "kiri-update status --json | python3 -m json.tool"
check "kiri-update: status --json has the documented keys" sh -c "kiri-update status --json | python3 -c 'import json, sys; d = json.load(sys.stdin); assert {\"version\", \"latest\", \"last_check\", \"kwin_built\", \"kwin_running\", \"effects_current\", \"automatic\", \"units\", \"log\"} <= set(d)'"
check "kiri-update: status -q prints nothing" sh -c "[ -z \"\$(kiri-update -q status)\" ]"
check "kiri-update: log exits 0" rc_is 0 kiri-update log -n 5
check "kiri-update: a release answer that is not JSON prints no traceback" sh -c "echo 'not json' >'$HOME/rel.json'; ! KIRI_UPDATE_API=file://'$HOME'/rel.json kiri-update install 2>&1 | grep -q Traceback"
check "kiri-update: install with an unreachable server exits 1" rc_is 1 env KIRI_UPDATE_API=file:///nonexistent kiri-update install
check "niri2kiri: a missing config exits 1 with a message" stderr_has "^niri2kiri: can't read /nonexistent/x.kdl" niri2kiri /nonexistent/x.kdl
check "niri2kiri: a missing config exits 1" rc_is 1 niri2kiri /nonexistent/x.kdl
check "niri2kiri: an extra argument exits 2" rc_is 2 niri2kiri a b c
check "niri2kiri: --completion needs a known shell (exit 2)" rc_is 2 niri2kiri --completion tcsh
check "niri2kiri: --json of the repository's default config" sh -c "niri2kiri --json '$repo/src/tests/fixtures/niri-default.kdl' 2>/dev/null | python3 -m json.tool"
check "niri2kiri: default config path is used" sh -c "mkdir -p '$HOME/.config/niri' && cp '$repo/src/tests/fixtures/niri-default.kdl' '$HOME/.config/niri/config.kdl' && niri2kiri --json 2>/dev/null | python3 -m json.tool; r=\$?; rm -rf '$HOME/.config/niri'; exit \$r"
check "niri2kiri: -q hides the skipped lines" stderr_empty niri2kiri -q --json "$repo/src/tests/fixtures/niri-default.kdl"
check "niri2kiri: an unclosed type annotation does not hang" sh -c "printf '(' >'$HOME/bad.kdl' && timeout 10 niri2kiri --json '$HOME/bad.kdl' >/dev/null 2>&1"
check "niri2kiri: a multi-line spawn-sh bind makes a valid .desktop file (no raw line break)" python3 -I -c "import importlib.util as u; sp = u.spec_from_file_location('n', '$repo/tools/niri2kiri.py'); n = u.module_from_spec(sp); sp.loader.exec_module(n); t = n.spawn_files([('Meta+M', ['sh', '-c', 'echo a' + chr(10) + ' echo b'])]); assert all(l == '' or '=' in l or l[0] in '[#' for v in t.values() for l in v.split(chr(10))), t"
check "niri2kiri: -- ends the options" stderr_has "can't read --json" niri2kiri -- --json
datadir=${XDG_DATA_HOME:-$HOME/.local/share}
for t in kiri-mode kiri-update niri2kiri; do
    check "install: man page $t.1 installed" test -s "$datadir/man/man1/$t.1"
    check "install: bash completion for $t" test -s "$datadir/bash-completion/completions/$t"
    check "install: zsh completion for $t" test -s "$datadir/zsh/site-functions/_$t"
    check "install: fish completion for $t" test -s "$HOME/.config/fish/completions/$t.fish"
    check "install: bash completion of $t parses (bash -n)" bash -n "$datadir/bash-completion/completions/$t"
    if command -v man >/dev/null 2>&1; then
        check "install: $t's man page renders without warnings (man)" sh -c "[ -z \"\$(MANWIDTH=80 man --warnings -l '$datadir/man/man1/$t.1' 2>&1 >/dev/null)\" ]"
        check "install: man finds $t through PATH" sh -c "man -w $t | grep -q '$t.1'"
    elif command -v groff >/dev/null 2>&1; then
        check "install: $t's man page renders without warnings (groff)" sh -c "[ -z \"\$(groff -man -ww -Tutf8 -z '$datadir/man/man1/$t.1' 2>&1)\" ]"
    fi
    if command -v zsh >/dev/null 2>&1; then check "install: zsh completion of $t parses (zsh -n)" zsh -n "$datadir/zsh/site-functions/_$t"; fi
    if command -v fish >/dev/null 2>&1; then check "install: fish completion of $t parses (fish --no-execute)" fish --no-execute "$HOME/.config/fish/completions/$t.fish"; fi
done
check "install: bash completion completes kiri-mode commands" bash -c ". '$datadir/bash-completion/completions/kiri-mode'; COMP_WORDS=(kiri-mode to); COMP_CWORD=1; _kiri_mode; [ \"\${COMPREPLY[0]}\" = toggle ]"
check "install: bash completion completes niri2kiri options" bash -c ". '$datadir/bash-completion/completions/niri2kiri'; COMP_WORDS=(niri2kiri --rem); COMP_CWORD=1; _niri2kiri; [ \"\${COMPREPLY[0]}\" = --remove-spawn ]"

kiri_state() {
    check "$1: kiri mode" eq "$(rk Plugins kiriEnabled)" true
    check "$1: script loaded" script_on
    check "$1: kiri_motion loaded" is_loaded kiri_motion
    check "$1: kiri_decorations loaded" is_loaded kiri_decorations
    check "$1: slide unloaded" not_loaded slide
    check "$1: fade unloaded" not_loaded fade
    check "$1: focus policy ClickToFocus" eq "$(rk Windows FocusPolicy)" ClickToFocus
    check "$1: rollover false" eq "$(rk Windows RollOverDesktops)" false
    check "$1: rows follow the live desktop count (dynamic desktops)" eq "$(rk Desktops Rows)" "$(qdbus6 org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Get org.kde.KWin.VirtualDesktopManager count)"
    check "$1: user focus policy kept" eq "$(rk Kiri-mode focusPolicy)" FocusUnderMouse
    check "$1: user rollover kept" eq "$(rk Kiri-mode rollOver)" true
    check "$1: user rows kept" eq "$(rk Kiri-mode rows)" 1
    check "$1: edge tiling and snapping off in kwinrc" eq "$(rk Windows ElectricBorderTiling)$(rk Windows ElectricBorderMaximize)$(rk Windows BorderSnapZone)$(rk Windows WindowSnapZone)$(rk Windows CenterSnapZone)" falsefalse000
    check "$1: user snap zone kept" eq "$(rk Kiri-mode borderSnapZone)" 15
    check "$1: edge tiling and snapping off in KWin" eq "$(live_opts)" "OPT tiling=false max=false border=0 win=0 center=0"
}
plasma_state() {
    check "$1: plasma mode" eq "$(rk Plugins kiriEnabled)" false
    check "$1: script not loaded" script_off
    check "$1: kiri_motion unloaded" not_loaded kiri_motion
    check "$1: kiri_decorations unloaded" not_loaded kiri_decorations
    check "$1: kiri_swipe unloaded" not_loaded kiri_swipe
    check "$1: slide loaded" is_loaded slide
    check "$1: fade loaded (user chose it)" is_loaded fade
    check "$1: focus policy back" eq "$(rk Windows FocusPolicy)" FocusUnderMouse
    check "$1: rollover back" eq "$(rk Windows RollOverDesktops)" true
    check "$1: rows back" eq "$(rk Desktops Rows)" 1
    check "$1: edge tiling and snapping back in kwinrc (default keys removed)" eq "$(rk Windows ElectricBorderTiling)$(rk Windows ElectricBorderMaximize)$(rk Windows WindowSnapZone)$(rk Windows CenterSnapZone)/$(rk Windows BorderSnapZone)" "/15"
    check "$1: edge tiling and snapping back in KWin" eq "$(live_opts)" "OPT tiling=true max=true border=15 win=10 center=0"
    check "$1: saved values gone" eq "$(rk Kiri-mode focusPolicy)$(rk Kiri-mode rows)" ""
}
kiri_state "after install"
for step in plasma kiri plasma; do
    echo "-- kiri-mode $step"
    kiri-mode $step --no-osd
    sleep 1
    if [ $step = kiri ]; then kiri_state "$step"; else plasma_state "$step"; fi
done
echo "-- Plasma mode switched on without kiri-mode (KWin Scripts page): the values saved before stay the user's"
kiri-mode kiri --no-osd; sleep 2
w Plugins kiriEnabled false
kiri-mode kiri --no-osd; sleep 2
kiri-mode plasma --no-osd; sleep 1
plasma_state "after a leftover Kiri mode"
check "after a leftover Kiri mode: user desktops back" eq "$(qdbus6 org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Get org.kde.KWin.VirtualDesktopManager count)" 3
echo "-- fast switching: the effects are all there after every switch to Kiri"
for round in 1 2 3 4 5 6; do
    kiri-mode plasma --no-osd
    [ $((round % 2)) = 0 ] && sleep 0.3
    kiri-mode kiri --no-osd
    sleep 8
    check "fast $round: kiri_decorations loaded" is_loaded kiri_decorations
    check "fast $round: kiri_motion loaded" is_loaded kiri_motion
    check "fast $round: kiri_swipe loaded" is_loaded kiri_swipe
    check "fast $round: script loaded" script_on
done
echo "-- timing: a switch is done when kiri-mode returns (no waiting after it), quickly, and stays done"
ms() { echo $(($(date +%s%N) / 1000000)); }
kiri_now() {
    script_on && is_loaded kiri_decorations && is_loaded kiri_motion && is_loaded kiri_swipe && is_loaded kiri_overview &&
        is_loaded kiri_desktop_switch && not_loaded slide && not_loaded fade && not_loaded overview && not_loaded scale &&
        eq "$(rk Windows FocusPolicy)" ClickToFocus
}
plasma_now() {
    script_off && not_loaded kiri_decorations && not_loaded kiri_motion && not_loaded kiri_overview && is_loaded slide &&
        is_loaded fade && is_loaded overview && eq "$(rk Windows FocusPolicy)" FocusUnderMouse
}
max_ms=700
sleep 3
for round in 1 2 3; do
    t0=$(ms); kiri-mode plasma --no-osd; t1=$(ms)
    check "timing $round: Plasma mode when kiri-mode plasma returns" plasma_now
    sleep 3
    check "timing $round: still Plasma mode 3 s later" plasma_now
    t2=$(ms); kiri-mode kiri --no-osd; t3=$(ms)
    check "timing $round: Kiri mode when kiri-mode kiri returns" kiri_now
    sleep 3
    check "timing $round: still Kiri mode 3 s later" kiri_now
    echo "     round $round: to Plasma $((t1 - t0)) ms, to Kiri $((t3 - t2)) ms"
    check "timing $round: to Plasma within $max_ms ms" test $((t1 - t0)) -lt $max_ms
    check "timing $round: to Kiri within $max_ms ms" test $((t3 - t2)) -lt $max_ms
done
echo "-- a kiri effect unloaded and loaded again while Kiri runs gets its state from the script within a few seconds"
state_of() { qdbus6 org.kde.KWin "$1" "$2.debugState" 2>/dev/null; }
wait_state() { for _ in $(seq 1 12); do [ "$(state_of "$1" "$2")" = "$3" ] && return 0; sleep 0.5; done; return 1; }
for pair in "kiri_decorations /KiriDecorations org.kde.kiri.Decorations config" "kiri_overview /KiriOverview org.kde.kiri.Overview style"; do
    set -- $pair
    wait_state "$2" "$3" "$4"
    check "reload $1: has its state at first" eq "$(state_of "$2" "$3")" "$4"
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect "$1" >/dev/null 2>&1
    qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect "$1" >/dev/null 2>&1
    check "reload $1: loaded again" is_loaded "$1"
    sleep 1
    check "reload $1: its D-Bus object is still there" qdbus6 org.kde.KWin "$2"
    wait_state "$2" "$3" "$4"
    check "reload $1: gets its state back" eq "$(state_of "$2" "$3")" "$4"
done
echo "-- toggle, status"
kiri-mode plasma --no-osd; sleep 1
kiri-mode toggle --no-osd; sleep 1
kiri_state "toggle"
check "status says kiri" eq "$(kiri-mode status | head -1)" "kiri mode"
check "status exits 0 in Kiri mode" rc_is 0 kiri-mode -q status
check "status --json is valid JSON" sh -c "kiri-mode status --json | python3 -m json.tool"
check "status --json says kiri, script loaded" sh -c "kiri-mode status --json | python3 -c 'import json, sys; d = json.load(sys.stdin); assert d[\"mode\"] == \"kiri\" and d[\"script_loaded\"] is True and \"kiri_motion\" in d[\"effects_loaded\"]'"
check "status -q prints nothing" sh -c '[ -z "$(kiri-mode -q status)" ]'
kiri-mode plasma --no-osd; sleep 1
check "status exits 3 in Plasma mode" rc_is 3 kiri-mode -q status
check "status --json says plasma" sh -c "kiri-mode status --json 2>/dev/null | python3 -c 'import json, sys; d = json.load(sys.stdin); assert d[\"mode\"] == \"plasma\" and d[\"script_loaded\"] is False'"
kiri-mode toggle --no-osd; sleep 1
check "toggle from Plasma goes to Kiri mode" rc_is 0 kiri-mode -q status
echo "-- with windows open: every way back from Plasma mode really tiles them and the Kiri shortcuts work"
# Kiri tiles only windows on exactly one activity, so the activity manager has to run; the windows are real Wayland clients
[ -x /usr/lib/kactivitymanagerd ] && { nice /usr/lib/kactivitymanagerd >"$HOME/kamd.log" 2>&1 & sleep 3; }
WAYLAND_DISPLAY=$(ls "$XDG_RUNTIME_DIR" | grep -m1 '^wayland-[0-9]*$')
for _ in 1 2 3; do WAYLAND_DISPLAY=$WAYLAND_DISPLAY QT_QPA_PLATFORM=wayland konsole --separate >/dev/null 2>&1 & sleep 3; done
sleep 2
# "<windows> <windows without title bar> <index of the active one>": Kiri takes the title bars off the windows it tiles
layout_now() {
    cat >"$HOME/lay.js" <<'JS'
var n = 0, nb = 0, act = -1;
workspace.windowList().forEach(function (w) {
    if (!w.normalWindow) { return; }
    if (w === workspace.activeWindow) { act = n; }
    n++;
    if (w.noBorder) { nb++; }
});
callDBus("org.kiri.Probe", "/p", "org.kiri.Probe", "report", "LAY " + n + " " + nb + " " + act);
callDBus("org.kde.KWin", "/Scripting", "org.kde.kwin.Scripting", "unloadScript", "kiri-layprobe");
JS
    timeout 6 dbus-monitor "interface='org.kiri.Probe'" >"$HOME/lay.out" 2>&1 &
    _mon=$!
    sleep 0.7
    qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript kiri-layprobe >/dev/null 2>&1
    _id=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$HOME/lay.js" kiri-layprobe)
    qdbus6 org.kde.KWin /Scripting/Script$_id org.kde.kwin.Script.run >/dev/null
    sleep 1
    grep -o 'LAY [-0-9 ]*' "$HOME/lay.out" | tail -1 | cut -c5-
    kill $_mon 2>/dev/null; wait $_mon 2>/dev/null
}
all_tiled() { set -- $(layout_now); [ -n "$1" ] && [ "$1" -ge 3 ] && [ "$1" = "$2" ]; }
none_tiled() { set -- $(layout_now); [ -n "$1" ] && [ "$1" -ge 3 ] && [ "$2" = 0 ]; }
key() { qdbus6 org.kde.kglobalaccel "/component/$1" org.kde.kglobalaccel.Component.invokeShortcut "$2" >/dev/null 2>&1; sleep 1; }
# a Kiri shortcut reaches the script: focus-left moves the focus, focus-right gives it back
shortcuts_work() {
    _a=$(layout_now | cut -d' ' -f3)
    key kiri focus-left
    _b=$(layout_now | cut -d' ' -f3)
    key kiri focus-right
    _c=$(layout_now | cut -d' ' -f3)
    [ "$_a" != "$_b" ] && [ "$_a" = "$_c" ]
}
kiri-mode kiri --no-osd; sleep 3
check "windows: tiled in Kiri mode" all_tiled
check "windows: Kiri shortcuts work in Kiri mode" shortcuts_work
for how in "toggle" "kiri" "kglobalaccel"; do
    kiri-mode plasma --no-osd; sleep 2
    check "windows: back from Plasma mode via $how: not tiled while in Plasma mode" none_tiled
    case $how in
        toggle) kiri-mode toggle --no-osd ;;
        kiri) kiri-mode kiri --no-osd ;;
        kglobalaccel) key kiri_mode_desktop _launch ;;
    esac
    sleep 4
    check "windows: back from Plasma mode via $how: tiled" all_tiled
    check "windows: back from Plasma mode via $how: Kiri shortcuts work" shortcuts_work
done
echo "-- a script KWin lists as loaded that does not run is replaced"
kiri-mode plasma --no-osd; sleep 2
echo '// does nothing' >"$HOME/dead.js"
dead_script() { _i=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$HOME/dead.js" kiri); qdbus6 org.kde.KWin /Scripting/Script$_i org.kde.kwin.Script.run >/dev/null; }
dead_script
check "dead script: left behind in Plasma mode" script_on
kiri-mode toggle --no-osd; sleep 4
check "dead script: toggle to Kiri mode tiles the windows" all_tiled
check "dead script: toggle to Kiri mode, shortcuts work" shortcuts_work
# a script that is loaded in Kiri mode but never sent its settings: kiri-mode kiri starts it again
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect kiri_decorations >/dev/null 2>&1
qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript kiri >/dev/null 2>&1; sleep 1
dead_script
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.loadEffect kiri_decorations >/dev/null 2>&1; sleep 1
kiri-mode kiri --no-osd; sleep 4
check "dead script: kiri-mode kiri in Kiri mode starts a new one" shortcuts_work
check "dead script: ... and the effect has its settings" eq "$(qdbus6 org.kde.KWin /KiriDecorations org.kde.kiri.Decorations.debugState)" config
echo "-- a script replaced in the running session is the one that starts (KWin's QML cache keeps old code by URL)"
sm=$HOME/.local/share/kwin/scripts/kiri/contents/ui/main.qml
cp "$sm" "$HOME/main.qml.orig"
kiri-mode plasma --no-osd; sleep 2
sed -i '0,/Component.onCompleted: {/s//Component.onCompleted: { if (true) return;/' "$sm"
kiri-mode kiri --no-osd; sleep 4
check "replaced script: the new (here: broken) main.qml runs, nothing is tiled" none_tiled
kiri-mode plasma --no-osd; sleep 2
cp "$HOME/main.qml.orig" "$sm"
kiri-mode kiri --no-osd; sleep 4
check "replaced script: the restored main.qml tiles again" all_tiled
pkill -x konsole; sleep 1
echo "-- user changes focus policy in Kiri mode, then switches to Plasma"
w Windows FocusPolicy FocusFollowsMouse
kiri-mode plasma --no-osd; sleep 1
check "a change made in Kiri mode is kept" eq "$(rk Windows FocusPolicy)" FocusFollowsMouse
w Windows FocusPolicy FocusUnderMouse
echo "-- restart of kwin in Plasma mode stays Plasma"
stop_kwin; start_kwin
plasma_state "restart plasma"
echo "-- restart of kwin in Kiri mode comes back as Kiri"
kiri-mode kiri --no-osd; sleep 1
stop_kwin; start_kwin
wait_effect kiri_motion
check "restart kiri: script loaded" script_on
check "restart kiri: kiri_motion loaded" is_loaded kiri_motion
check "restart kiri: slide unloaded" not_loaded slide
check "restart kiri: values saved" eq "$(rk Kiri-mode focusPolicy)" FocusUnderMouse
kiri-mode plasma --no-osd; sleep 1
plasma_state "after restart"
echo "-- uninstall"
kiri-mode kiri --no-osd; sleep 1
(cd "$repo" && sh tools/uninstall.sh --yes </dev/null >"$HOME/uninstall.log" 2>&1); tail -2 "$HOME/uninstall.log"
sleep 1
dump >"$HOME/after.txt"
check "uninstall: kwinrc as before install" diff_show "$HOME/before.txt" "$HOME/after.txt"
diff "$HOME/before.txt" "$HOME/after.txt"
check "uninstall: kiri-mode removed" test ! -e "$HOME/.local/bin/kiri-mode"
for t in kiri-mode kiri-update niri2kiri; do
    check "uninstall: man page and completions of $t removed" sh -c "! test -e '$datadir/man/man1/$t.1' && ! test -e '$datadir/bash-completion/completions/$t' && ! test -e '$datadir/zsh/site-functions/_$t' && ! test -e '$HOME/.config/fish/completions/$t.fish'"
done
check "uninstall: desktop file removed" test ! -e "$HOME/.local/share/applications/kiri-mode.desktop"
check "uninstall: PATH files removed" sh -c '! test -e "$1" && ! test -e "$2"' - "$HOME/.config/environment.d/kiri-path.conf" "$HOME/.config/plasma-workspace/env/kiri-path.sh"
check "uninstall: script not loaded" script_off
check "uninstall: kiri_motion unloaded" not_loaded kiri_motion
check "uninstall: slide loaded" is_loaded slide
echo "-- migration of a 0.10.5 install"
w Windows FocusPolicy ClickToFocus; w Windows RollOverDesktops false; w Desktops Rows 3
kwriteconfig6 --file kwinrc --group Kiri-install --key modeSwitch --delete
w Kiri-install focusPolicyBefore FocusUnderMouse; w Kiri-install rollOverBefore true; w Kiri-install effectsEnabled done
w Plugins slideEnabled false; w Plugins fadeEnabled false; w Plugins kiri_motionEnabled true; w Plugins kiriEnabled true
(cd "$repo" && sh tools/install.sh </dev/null >"$HOME/install2.log" 2>&1); sleep 3; relogin
check "migrated: Plasma effect keys gone" eq "$(rk Plugins slideEnabled)$(rk Plugins fadeEnabled)$(rk Plugins kiri_motionEnabled)" ""
check "migrated: focus policy moved" eq "$(rk Kiri-mode focusPolicy)" FocusUnderMouse
check "migrated: rollover moved" eq "$(rk Kiri-mode rollOver)" true
check "migrated: old keys gone" eq "$(rk Kiri-install focusPolicyBefore)$(rk Kiri-install rollOverBefore)" ""
check "migrated: kiri mode" script_on
kiri-mode plasma --no-osd; sleep 1
check "migrated: plasma restores focus policy" eq "$(rk Windows FocusPolicy)" FocusUnderMouse
check "migrated: plasma restores rollover" eq "$(rk Windows RollOverDesktops)" true
echo "-- settings backup: a script removal in System Settings loses [Script-kiri], install.sh brings it back"
backup=$HOME/.config/kiri-settings-backup
bk() { kreadconfig6 --file "$backup" --group Script-kiri --key "$1"; }
kiri-mode kiri --no-osd; sleep 3
w Script-kiri animationsSlowdown 2.5; w Script-kiri gestureScroll false
qdbus6 org.kde.KWin /KWin org.kde.KWin.reconfigure >/dev/null 2>&1; sleep 3
check "backup: written while Kiri runs" eq "$(bk animationsSlowdown)" 2.5
check "backup: has every key" eq "$(bk gestureScroll)" false
kpackagetool6 --type=KWin/Script --remove kiri >/dev/null 2>&1
echo "     after the removal: [Script-kiri] has $(awk '/^\[/{g=($0=="[Script-kiri]");next} g&&NF' "$HOME/.config/kwinrc" | wc -l) lines"
kwriteconfig6 --file kwinrc --group Script-kiri --delete-group >/dev/null 2>&1 || true
sed -i '/^\[Script-kiri\]/,/^$/d' "$HOME/.config/kwinrc"
qdbus6 org.kde.KWin /KWin org.kde.KWin.reconfigure >/dev/null 2>&1; sleep 3
check "backup: kept when the group is gone" eq "$(bk animationsSlowdown)" 2.5
check "backup: group really gone" eq "$(rk Script-kiri animationsSlowdown)" ""
(cd "$repo" && sh tools/install.sh </dev/null >"$HOME/install3.log" 2>&1); grep "Restored" "$HOME/install3.log"
check "backup: install says it restored" grep -q "^Restored [0-9]* Kiri settings from " "$HOME/install3.log"
check "backup: setting is back" eq "$(rk Script-kiri animationsSlowdown)" 2.5
check "backup: second setting is back" eq "$(rk Script-kiri gestureScroll)" false
(cd "$repo" && sh tools/install.sh </dev/null >"$HOME/install4.log" 2>&1)
check "backup: no restore when kwinrc has settings" sh -c '! grep -q "^Restored" "$HOME/install4.log"'
# a deliberate reset: the settings page removes the backup, then nothing is restored
rm -f "$backup"; sed -i '/^\[Script-kiri\]/,/^$/d' "$HOME/.config/kwinrc"
(cd "$repo" && sh tools/install.sh </dev/null >"$HOME/install5.log" 2>&1)
check "backup: no backup, no restore" eq "$(rk Script-kiri animationsSlowdown)" ""
w Script-kiri animationsSlowdown 3; qdbus6 org.kde.KWin /KWin org.kde.KWin.reconfigure >/dev/null 2>&1; sleep 3
check "backup: written again" eq "$(bk animationsSlowdown)" 3
echo "-- automatic updates: --no-updates / --updates, and the question (Enter = yes)"
(cd "$repo" && sh tools/install.sh --no-updates </dev/null >"$HOME/install6.log" 2>&1)
check "updates: --no-updates turns them off" test -e "$HOME/.local/share/kiri/updates-off"
(cd "$repo" && sh tools/install.sh </dev/null >"$HOME/install7.log" 2>&1)
check "updates: a later install without a flag keeps them off" test -e "$HOME/.local/share/kiri/updates-off"
(cd "$repo" && sh tools/install.sh --updates </dev/null >"$HOME/install8.log" 2>&1)
check "updates: --updates turns them on" test ! -e "$HOME/.local/share/kiri/updates-off"
if command -v script >/dev/null 2>&1; then
    (cd "$repo" && printf 'y\nn\nn\n' | script -qec "sh tools/install.sh" /dev/null >"$HOME/install9.log" 2>&1)
    check "updates: the question asks" grep -q "Turn on automatic updates? \[Y/n\]" "$HOME/install9.log"
    check "updates: answering n turns them off" test -e "$HOME/.local/share/kiri/updates-off"
    (cd "$repo" && printf 'y\n\nn\n' | script -qec "sh tools/install.sh" /dev/null >"$HOME/install10.log" 2>&1)
    check "updates: Enter turns them on" test ! -e "$HOME/.local/share/kiri/updates-off"
fi
(cd "$repo" && sh tools/uninstall.sh --yes --purge </dev/null >"$HOME/uninstall2.log" 2>&1)
check "uninstall --purge: backup removed" test ! -e "$backup"
stop_kwin
echo "failures: $fail"
exit $fail
