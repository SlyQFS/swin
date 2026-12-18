#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if (( EUID == 0 )); then echo 'Run as your KDE user, without sudo.' >&2; exit 1; fi
for tool in python3 cargo rustc c++ pkg-config systemctl kbuildsycoca6; do
    command -v "$tool" >/dev/null || { echo "Missing $tool" >&2; exit 1; }
done
python3 -c 'import curses, fcntl' || { echo 'Install Python 3 with curses support.' >&2; exit 1; }
pkg-config --print-errors --exists 'Qt6Core >= 6.8' Qt6Widgets Qt6Quick Qt6QuickWidgets KF6WindowSystem
systemctl --user show-environment >/dev/null
./swin build
config_home=${XDG_CONFIG_HOME:-}
[[ $config_home == /* ]] || config_home="$HOME/.config"
if [[ -L $HOME/.local/bin/swin && -f $config_home/systemd/user/swin.service && -f $HOME/.local/lib/sly-smooth/files.json ]]; then
    ./swin refresh
else
    ./swin install
fi
./swin status
echo 'Open preferences with ~/.local/bin/swin ui'
