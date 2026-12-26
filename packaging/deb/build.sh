#!/usr/bin/env bash
# Build on the target Debian/Ubuntu release with Qt >= 6.8 and Rust 2024.
set -euo pipefail
cd "$(dirname "$0")/../.."
command -v dpkg-deb >/dev/null
pkg-config --atleast-version=6.8 Qt6Core
version=$(awk -F'"' '/^version = /{print $2; exit}' Cargo.toml)
arch=$(dpkg --print-architecture)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
for manifest in Cargo.toml glass/Cargo.toml scroll/Cargo.toml; do
    cargo build --locked --release --target-dir "$tmp/target" --manifest-path "$manifest"
done
stage="$tmp/pkg"
dest="$stage/usr/lib/swin"
install -Dm755 -t "$dest" swin desktop "$tmp"/target/release/{sly-smooth,libsly_smooth.so,libsly_scroll.so,libsly_glass.so}
install -m644 -t "$dest" preferences.py tui.py
install -Dm755 -t "$dest/bench" bench/{diagnose,gpu-apps,mouse,resources}
install -m644 bench/reports.sh "$dest/bench/"
install -d "$stage/usr/bin" "$stage/DEBIAN"
ln -s ../lib/swin/swin "$stage/usr/bin/swin"
install -Dm644 swin.service "$stage/usr/lib/systemd/user/swin.service"
install -Dm644 README.md "$stage/usr/share/doc/swin/README.md"
install -Dm644 LICENSE "$stage/usr/share/doc/swin/LICENSE"
install -Dm644 -t "$stage/usr/share/doc/swin/docs" docs/{swin,terminal}.svg docs/settings.png
cat > "$stage/DEBIAN/control" <<CONTROL
Package: swin
Version: $version
Architecture: $arch
Maintainer: SlyQFS <slyqfs@users.noreply.github.com>
Section: utils
Priority: optional
Depends: bash, coreutils, gawk, python3, systemd, libqt6core6t64 (>= 6.8) | libqt6core6 (>= 6.8), libqt6widgets6t64 | libqt6widgets6, libqt6quick6, libqt6quickwidgets6, libstdc++6, libkf6windowsystem6, libkf6service-bin
Description: Qt animation timing, wheel smoothing and blur for KDE Plasma
CONTROL
mkdir -p packaging/deb/out
dpkg-deb --root-owner-group --build "$stage" "packaging/deb/out/swin_${version}_${arch}.deb"
