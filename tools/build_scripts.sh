#!/usr/bin/env bash
# Compiles mod/Source/Scripts into mod/Scripts with pex (github.com/cecell/skqe-papyrus-tools, 0.99 or newer), then
# checks the user flag tables. Replaces Caprica, which miscompiled `== 09` as `== 0` and `Bool == 1` inside && chains.
#
#   PEX=<pex binary> ENDERAL_DATA=<Enderal SE folder with E - Misc.bsa> \
#   SKSE_SOURCE=<SKSE's Scripts/Source> [PTNG_SOURCE=<Papyrus Tweaks NG's Scripts/Source>] tools/build_scripts.sh
#
# Without PTNG_SOURCE (Papyrus Tweaks NG not installed, e.g. Open Papyrus instead) a declaration stub of the one
# function EnderalAllTogether.psc calls is written to $WORK/ptng. It returns Bool like the real one: declared without a
# return type, EnderalAllTogether.pex compiles differently.
#
# Vanilla and Enderal scripts are imported as declaration stubs (tools/pex_stubs.py), never with pex's --resolve:
# a compiled script has no default parameter values, and --resolve fills an omitted argument with 0 instead of the
# real default (ImageSpaceModifier.Apply(0.0), EffectShader.Play(x, 0.0)). The stubs carry the defaults.
set -euo pipefail

: "${PEX:?path to the pex binary}" "${ENDERAL_DATA:?Enderal SE data folder}"
: "${SKSE_SOURCE:?SKSE Scripts/Source folder}"

root=$(cd "$(dirname "$0")/.." && pwd)
work=${WORK:-$root/build/scripts}
mkdir -p "$work"

if [ -z "${PTNG_SOURCE:-}" ]; then
    PTNG_SOURCE=$work/ptng
    mkdir -p "$PTNG_SOURCE"
    printf 'Scriptname PapyrusTweaks Hidden\r\nBool Function DisableFastMode() global native\r\n' > "$PTNG_SOURCE/PapyrusTweaks.psc"
fi

# Stubs, made once: E - Misc.bsa holds every compiled script Enderal uses, vanilla ones included (Enderal's
# Skyrim - Misc.bsa is an empty placeholder). Delete $WORK/stubs to remake them.
if [ ! -d "$work/stubs" ]; then
    rm -rf "$work/pex" "$work/stubs.tmp"
    python3 -I "$root/tools/bsa_extract.py" "$ENDERAL_DATA/E - Misc.bsa" "$work/pex" --filter scripts/ >/dev/null
    python3 -I "$root/tools/pex_stubs.py" "$work/pex/scripts" "$work/stubs.tmp" >/dev/null
    mv "$work/stubs.tmp" "$work/stubs"
fi

src=$root/mod/Source/Scripts
"$PEX" compile "$src" --flags "$root/tools/TESV_Papyrus_Flags.flg" \
    --import "$src;$SKSE_SOURCE;$PTNG_SOURCE;$work/stubs" --out "$root/mod/Scripts"
python3 -I "$root/tools/pex_flaggaps.py" "$root/mod/Scripts"
