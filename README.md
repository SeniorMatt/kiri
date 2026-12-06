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

Needs Plasma 6.6 or newer (Kubuntu 26.04 LTS works). On Plasma 6.6 the overview builds its views again at every opening, and there are no per-screen desktops (KWin 6.7 added them).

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
> The store version is a lite version: only the KWin script. The overview, touchpad gestures, Kiri's own animations,
> the rounded focus rings, `kiri-mode` and `niri2kiri` are missing, because the store can only ship the script. For
> the full Kiri, use the AUR package or `install.sh` above.
>
> The store version offers the full install once, in a small popup: "Install full version" opens a terminal that
> downloads the matching release from GitHub, checks its sha256 and runs `install.sh` (nothing runs before you press
> the button). The full install replaces the store copy. If you remove the script from KWin Scripts later, the rest of
> a full install (effects, `kiri-update`, its timers) removes itself a few minutes afterwards; `./uninstall.sh`
> does it at once and keeps your settings unless you add `--purge`.

### After installing

`kiri-mode toggle` switches between Kiri and plain Plasma. Coming from niri?
`niri2kiri ~/.config/niri/config.kdl --apply` brings your settings over.

Kiri checks for a new release once a day and asks before installing it. Its effects are built against your KWin, so
after a KWin update it rebuilds them by itself (then log out and in). `kiri-update off` turns this off; `kiri-update status` shows it.

## Languages

Kiri follows the system language: English, Russian, Ukrainian and German. The texts are in `po/` (`kiri.pot` and one file per
language); `install.sh` puts the compiled `kiri.mo` into `~/.local/share/locale`. The store version has no translations (the
store cannot ship them). To add a language, copy `po/kiri.pot` to `po/<lang>.po`, translate it, run `tools/i18n-check.sh`
and `make package`; `tools/i18n-extract.sh` brings the files up to date after the texts change.

## Build

    make package

## License

GPLv3
