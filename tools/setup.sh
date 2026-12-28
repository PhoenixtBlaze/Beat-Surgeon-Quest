#!/bin/bash
# Prepares the folder to build for one game version: tools/setup.sh 1.45.3
set -e
cd "$(dirname "$0")/.."
declare -A full=([1.40.8]=1.40.8_7379 [1.45.3]=1.45.3_30054 [1.47.0]=1.47.0_38915)
[ -n "${full[$1]}" ] || { echo "Use one of: ${!full[*]}"; exit 1; }
rm -rf qpm.json qpm2.json qpm.shared.json qpm2.shared.json toolchain.json extern extern.cmake qpm_defines.cmake build
cp versions/"$1"/qpm*.json .
echo "${1//./}" > game.txt
git show HEAD:mod.template.json > mod.template.json 2>/dev/null || true
sed -i "s/@GAME_VERSION@/${full[$1]}/" mod.template.json
echo "Ready for ${full[$1]}. Next: qpm restore (qpm2 restore for 1.47.0)"
