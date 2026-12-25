#!/usr/bin/env bash
# Build on the target Fedora release with Qt >= 6.8, KF6, Rust 2024 and rpmbuild.
set -euo pipefail
cd "$(dirname "$0")/../.."
command -v rpmbuild >/dev/null
pkg-config --atleast-version=6.8 Qt6Core
version=$(awk -F'"' '/^version = /{print $2; exit}' Cargo.toml)
arch=$(rpm --eval '%{_arch}')
topdir=$(mktemp -d)
trap 'rm -rf -- "$topdir"' EXIT
mkdir -p "$topdir"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}

tar --format=gnu --sort=name --owner=0 --group=0 --numeric-owner --mtime=@0 \
    --mode='u+rwX,go+rX,go-w' --transform="flags=r;s,^,swin-$version/," \
    -cf - README.md packaging/deb/build.sh packaging/rpm/build.sh packaging/rpm/swin.spec \
    docs/{swin,terminal}.svg docs/settings.png Cargo.{toml,lock} build.rs src/*.{rs,cpp} \
    {glass,scroll}/{Cargo.toml,Cargo.lock,build.rs,src/lib.rs,src/*.cpp} \
    glass/src/settings.h swin swin.service install.sh desktop preferences.py tui.py \
    bench/{diagnose,gpu-apps,mouse,reports.sh,resources} | gzip -n >"$topdir/SOURCES/swin-$version.tar.gz"

rpmbuild -bb --define "_topdir $topdir" --define "swin_version $version" packaging/rpm/swin.spec
mkdir -p packaging/rpm/out
cp "$topdir/RPMS/$arch"/swin-"$version"-*."$arch".rpm packaging/rpm/out/
ls -lh packaging/rpm/out/swin-"$version"-*."$arch".rpm
