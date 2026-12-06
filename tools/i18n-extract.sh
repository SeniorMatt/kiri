#!/bin/sh
# Extracts every text Kiri translates (outside the settings page) into po/kiri.pot and merges it into po/<lang>.po:
#   tools/i18n-extract.sh            extract + merge
#   tools/i18n-extract.sh --check    fail if po/kiri.pot is out of date (nothing is written)
# Texts come from
#   - src/lib/**/*.ts: tr("...") trc("context", "...") trp("one", "many", n) trNoop("...")   (src/lib/utils/i18n.ts)
#   - src/lib/keyBindings/definition.ts: every `description: "..."` (translated where the shortcuts are registered)
#   - package/contents/ui/*.qml: i18nd("kiri", "...") i18ndc i18ndp i18ndcp
#   - tools/kiri-mode, tools/kiri-update: i18n "..." and i18nf "... %1 ..." ARG
# Translator comments are the ones that start with "i18n:" in the source. Needs xgettext, msgcat and msgmerge (gettext).
set -e
here=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$here")
cd "$root"
check=false
[ "$1" = --check ] && check=true

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
version=$(sed -n 's/.*"Version": *"\([^"]*\)".*/\1/p' package/metadata.json | head -1)
common="--from-code=UTF-8 --add-comments=i18n --no-wrap --package-name=kiri --package-version=$version
    --msgid-bugs-address=https://github.com/SeniorMatt/kiri/issues --copyright-holder=Kiri"

# definition.ts keeps its descriptions as plain `description: "..."` (tools/gen_config_ui.py reads them as they are);
# here each becomes a tr("...") call on the same line, so the reported places are right
mkdir -p "$tmp/src/lib/keyBindings"
awk '/^ *description: ".*",$/ { sub(/^ *description: /, ""); sub(/,$/, ""); print "tr(" $0 ");"; next } { print "" }' \
    src/lib/keyBindings/definition.ts >"$tmp/src/lib/keyBindings/definition.ts"

# shellcheck disable=SC2046
xgettext --language=JavaScript $common --keyword=tr:1 --keyword=trc:1c,2 --keyword=trp:1,2 --keyword=trNoop:1 \
    --keyword=i18nd:2 --keyword=i18ndc:2c,3 --keyword=i18ndp:2,3 --keyword=i18ndcp:2c,3,4 \
    -o "$tmp/js.pot" $(find src/lib -name '*.ts' ! -path src/lib/keyBindings/definition.ts | sort) package/contents/ui/*.qml
(cd "$tmp" && xgettext --language=JavaScript $common --keyword=tr:1 -o "$tmp/def.pot" src/lib/keyBindings/definition.ts)
xgettext --language=Shell $common --keyword=i18n:1 --keyword=i18nf:1 -o "$tmp/sh.pot" tools/kiri-mode tools/kiri-update

out=po/kiri.pot
$check && out="$tmp/kiri.pot"
msgcat --use-first --no-wrap --sort-by-file -o "$out" "$tmp/js.pot" "$tmp/def.pot" "$tmp/sh.pot"
# no creation date in the header: the template only changes when a text does
sed -i '/^"POT-Creation-Date:/d' "$out"

if $check; then
    cmp -s "$out" po/kiri.pot || { echo "i18n-extract: po/kiri.pot is out of date, run tools/i18n-extract.sh" >&2; exit 1; }
    exit 0
fi
for po in po/*.po; do
    [ -f "$po" ] || continue
    msgmerge --update --backup=none --no-fuzzy-matching --no-wrap --sort-by-file "$po" po/kiri.pot 2>&1 | tail -1
done
echo "po/kiri.pot: $(grep -c '^msgid ' po/kiri.pot) messages"
