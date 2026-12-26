#!/usr/bin/env bash
# Build the same source archive from a checkout or an unpacked release.
set -euo pipefail
cd "$(dirname "$0")"
version=$(awk -F= '/^pkgver=/{print $2}' packaging/arch/PKGBUILD)
name=swin-$version
out=packaging/arch/$name.tar.gz
tmp=$(mktemp "$out.XXXXXX")
trap 'rm -f -- "$tmp"' EXIT
tar --format=gnu --sort=name --owner=0 --group=0 --numeric-owner --mtime=@0 \
    --mode='u+rwX,go+rX,go-w' --transform="flags=r;s,^,$name/," \
    -cf - README.md README.ru.md LICENSE packaging/deb/build.sh packaging/rpm/build.sh packaging/rpm/swin.spec docs/{swin,terminal}.svg docs/settings.png Cargo.{toml,lock} build.rs src/*.{rs,cpp} \
    {glass,scroll}/{Cargo.toml,Cargo.lock,build.rs,src/lib.rs,src/*.cpp} \
    glass/src/settings.h swin swin.service install.sh desktop preferences.py tui.py \
    preview compare bench/{*.cpp,*.h,diagnose,gpu-apps,modes,monitor,mouse,quick,reports.sh,resources,settings} \
    tests/{install,package,preferences,terminal,shortcut,diagnostics,dolphin,dolphin.cpp,scroll,scroll.cpp,glass,glass.cpp} | gzip -n >"$tmp"
chmod 644 "$tmp"
mv -- "$tmp" "$out"
cd packaging/arch
exec makepkg "$@"
