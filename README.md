**English** | [Русский](https://github.com/SlyQFS/swin/blob/main/README.ru.md)

<p align="center">
  <img src="https://raw.githubusercontent.com/SlyQFS/swin/main/docs/swin.svg" width="720" alt="swin">
</p>

<p align="center"><strong>Smooth scrolling, animations and blur in KDE Plasma 6</strong></p>

<p align="center">
  <a href="https://github.com/SlyQFS/swin/releases/latest"><img src="https://img.shields.io/github/v/release/SlyQFS/swin?style=flat&label=release" alt="Latest release"></a>
  <img src="https://img.shields.io/badge/Plasma-6%20%E2%80%A2%20Wayland-3daee9?style=flat&logo=kde&logoColor=white" alt="Plasma: 6 • Wayland">
  <img src="https://img.shields.io/badge/Qt-6.8%2B-41cd52?style=flat&logo=qt&logoColor=white" alt="Qt: 6.8+">
  <img src="https://img.shields.io/badge/Rust-C%2B%2B-dea584?style=flat&logo=rust&logoColor=white" alt="Rust: C++">
</p>

**swin** adjusts animation smoothness in Dolphin and scrolling in System Settings. It also enables blur in Qt Quick applications (System Settings and System Monitor).


## Features

- Adjust animation refresh rates in stock KDE applications (suitable for high-refresh-rate monitors and non-standard refresh rates).
- Blur in System Settings and System Monitor.
- Lightweight, with low RAM and GPU usage.

## Screenshots

<p align="center">
  <img src="https://raw.githubusercontent.com/SlyQFS/swin/main/docs/terminal.svg" width="760" alt="swin terminal editor">
  <br><sub>Settings editor: swin ui</sub>
</p>

<p align="center">
  <img src="https://raw.githubusercontent.com/SlyQFS/swin/main/docs/settings.png" width="760" alt="System Settings with background blur">
  <br><sub>System Settings · Wayland · Glass 80%</sub>
</p>

## Installation


- **Arch Linux:** [release](https://github.com/SlyQFS/swin/releases/latest).

  ```bash
  sudo pacman -U ./swin-*-x86_64.pkg.tar.zst
  ```

- **Debian / Ubuntu:** [release](https://github.com/SlyQFS/swin/releases/latest).

  ```bash
  sudo apt install ./swin_*_amd64.deb
  ```

- **Fedora:** [release](https://github.com/SlyQFS/swin/releases/latest)

  ```bash
  sudo dnf install ./swin-*.fc42.x86_64.rpm
  ```

## Build from source

  ```bash
  git clone https://github.com/SlyQFS/swin.git
  cd swin
  ./install.sh
  ~/.local/bin/swin ui
  ```

## Usage

In `swin ui`, use the arrow keys, Space or Enter to change settings. Press S to save.

| Command | Action |
| --- | --- |
| `swin status` | Check integration status |
| `swin config` | Show settings |
| `swin refresh` | Refresh shortcuts after installing applications |
| `swin off` / `swin on` | Disable or enable integration |
| `swin diagnose` | Collect a 20-second resource usage report |

Configuration via the terminal:

```bash
swin config dolphin_rate 100
swin config dolphin_speed 125
swin config settings_glass 1
swin config settings_opacity 80
```

## Uninstall

To remove the integration while keeping your profile, run `swin uninstall` and remove swin with your package manager.


## License

[GPL 3.0](LICENSE)
