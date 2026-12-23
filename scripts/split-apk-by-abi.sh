#!/bin/bash
# NeoBandit: makes one APK per processor type from the regular APK (cores are stored uncompressed
# in the APK, so an APK for every processor would be about four times as big).
#
# usage: scripts/split-apk-by-abi.sh <input.apk> <output prefix> <keystore> <store password> <key alias> <key password>
# writes <output prefix>-<abi>.apk for arm64-v8a, armeabi-v7a, x86 and x86_64.
set -euo pipefail

input=$1
prefix=$2
keystore=$3
store_password=$4
key_alias=$5
key_password=$6

build_tools=$(ls -d "${ANDROID_HOME:-$ANDROID_SDK_ROOT}"/build-tools/* | sort -V | tail -1)
abis=(arm64-v8a armeabi-v7a x86 x86_64)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

for abi in "${abis[@]}"; do
    cp "$input" "$work/stripped.apk"
    # Libraries of the other processor types, and the old signature.
    others=()
    for other in "${abis[@]}"; do
        [ "$other" != "$abi" ] && others+=("lib/$other/*")
    done
    zip -q -d "$work/stripped.apk" "${others[@]}" 'META-INF/*.SF' 'META-INF/*.RSA' 'META-INF/*.EC' 'META-INF/MANIFEST.MF' || true
    # Uncompressed libraries must stay aligned to 16 KB pages to load from the APK.
    "$build_tools/zipalign" -f -P 16 4 "$work/stripped.apk" "$work/aligned.apk"
    "$build_tools/apksigner" sign --ks "$keystore" --ks-pass "pass:$store_password" \
        --key-pass "pass:$key_password" --ks-key-alias "$key_alias" \
        --out "$prefix-$abi.apk" "$work/aligned.apk"
    rm -f "$prefix-$abi.apk.idsig"
    "$build_tools/zipalign" -c -P 16 4 "$prefix-$abi.apk"
    echo "$prefix-$abi.apk"
done
