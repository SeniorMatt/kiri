# Kiri

[niri](https://github.com/YaLTeR/niri)'s scrolling tiling for KDE Plasma 6. Use with [this](https://github.com/xarblu/kwin-effects-better-blur-dx) for blur.

https://github.com/user-attachments/assets/48ccbf58-1997-4aeb-8b20-a97d1ef0f0f2

A fork of [Karousel](https://github.com/peterfajdiga/karousel) by Peter Fajdiga.

Windows are tiled in columns on an endless horizontal strip. Opening a window never squeezes the others: each column
keeps the width you gave it, and when the strip gets wider than the screen you scroll through it sideways. The focused
column is kept in view, centered when that makes sense.

Multiple monitors are fully supported: each monitor scrolls its own columns.

Other scrolling window managers: [niri](https://github.com/YaLTeR/niri), [PaperWM](https://github.com/paperwm/PaperWM)
and [Cardboard](https://gitlab.com/cardboardwm/cardboard).

## Install

Needs Plasma 6.6 or newer. 

### Universal install

Download `kiri_<version>.tar.gz` from [Releases](https://github.com/SeniorMatt/kiri/releases),
unpack it and run:

    ./install.sh

It shows what it will change and asks first. `./uninstall.sh` removes Kiri again, it also asks for removing all the config files.

### Arch / CachyOS

[kwin-kiri](https://aur.archlinux.org/packages/kwin-kiri) on the AUR, packaged by Joaquim Monteiro:

    yay -S kwin-kiri

### NixOS

Add the flake to your system flake. The module builds Kiri (script, effects, settings page, `kiri-mode`,
`niri2kiri`) against your own nixpkgs, so it matches your KWin and is rebuilt with it:

    inputs.kiri = {
      url = "github:SeniorMatt/kiri";
      inputs.nixpkgs.follows = "nixpkgs";
    };

    nixosConfigurations.<host> = nixpkgs.lib.nixosSystem {
      modules = [
        ./configuration.nix
        kiri.nixosModules.default
        { programs.kiri.enable = true; }
      ];
    };

### KDE Store

Kiri is also on the [KDE Store](https://store.kde.org/p/2382878/), so you can get it from the Get New page in KWin
Scripts.

> [!WARNING]
> The store version is a lite version: only the KWin script, without the overview, touchpad gestures, Kiri's own
> animations, the rounded focus rings, `kiri-mode` and `niri2kiri`. It offers to install the full version:
>
> 1. Press "Install full version" in the popup, or on its settings page and then Apply.
> 2. A terminal opens. Press Enter to download the release from GitHub and install it.
> 3. Log out and back in.

### After installing

`kiri-mode toggle` switches between Kiri and plain Plasma. Coming from niri?
`niri2kiri ~/.config/niri/config.kdl --apply` brings your settings over.

Kiri checks for a new release once a day and asks before installing it. Its effects are built against your KWin, so
after a KWin update it rebuilds them by itself (then log out and in). `kiri-update off` turns this off; `kiri-update status` shows it.

### Colors from the Plasma color scheme

Every color setting (focus ring, border, shadow, tab indicator, insert hint, backgrounds, overview, and the `from=`/`to=`
of a gradient) takes a color scheme role instead of a hex value, optionally with an opacity: `accent`, `text 20%`,
`from=accent to=link angle=45`. Kiri follows the scheme when it changes (light/dark switch, a new accent), no relogin.

| Role | Color scheme entry |
| --- | --- |
| `accent` | the accent color (System Settings > Colors), else the selection color |
| `highlight`, `highlighted-text` | Selection background / text |
| `window`, `window-text` | Window background / text |
| `view`, `text`, `inactive-text` | View background / text / inactive text |
| `link`, `visited-link` | View link / visited link |
| `focus`, `hover` | View focus / hover decoration |
| `positive`, `neutral`, `negative` | View positive / neutral / negative text |
| `button`, `button-text`, `header`, `header-text` | Button and Header background / text |
| `titlebar`, `titlebar-text`, `inactive-titlebar`, `inactive-titlebar-text` | Window Manager title bar colors |

The opacity is a percentage (`text 20%`) or 0 to 1 (`text 0.2`). Hex and CSS colors work as before. Without Kiri's
effects (the KDE Store version), the plain focus ring, border and tab indicator use the nearest color of the system
palette: the header and title bar roles there are the window colors.

## Build

    make package

Show off your setup in the [Setup Showcase](https://github.com/SeniorMatt/kiri/discussions/135).

If you enjoy Kiri, you can support it on [Ko-fi](https://ko-fi.com/seniormatthew) <3

## License

GPLv3
