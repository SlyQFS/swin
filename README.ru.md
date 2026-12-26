[English](https://github.com/SlyQFS/swin/blob/main/README.md) | **Русский**

<p align="center">
  <img src="https://raw.githubusercontent.com/SlyQFS/swin/main/docs/swin.svg" width="720" alt="swin">
</p>

<p align="center"><strong>Плавная прокрутка, анимации и размытие в KDE Plasma 6</strong></p>

<p align="center">
  <a href="https://github.com/SlyQFS/swin/releases/latest"><img src="https://img.shields.io/github/v/release/SlyQFS/swin?style=flat&label=release" alt="Последний релиз"></a>
  <img src="https://img.shields.io/badge/Plasma-6%20%E2%80%A2%20Wayland-3daee9?style=flat&logo=kde&logoColor=white" alt="Plasma: 6 • Wayland">
  <img src="https://img.shields.io/badge/Qt-6.8%2B-41cd52?style=flat&logo=qt&logoColor=white" alt="Qt: 6.8+">
  <img src="https://img.shields.io/badge/Rust-C%2B%2B-dea584?style=flat&logo=rust&logoColor=white" alt="Rust: C++">
</p>

**swin** настраивает плавность анимаций Dolphin, а также прокрутку системных настроек. Помимо этого, swin позволяет использовать размытие в приложениях на QT Quick (System Settings, System Monitor)


## Возможности

- Настройка частоты анимации в стоковых приложениях KDE (подходит для высокочастотных мониторов, а также с нестандартной герцовкой)
- Реализация блюра в System Settings, System Monitor
- Приложение легкое, не требует много ОЗУ и ГПУ

## Скриншоты

<p align="center">
  <img src="https://raw.githubusercontent.com/SlyQFS/swin/main/docs/terminal.svg" width="760" alt="Терминальный редактор swin">
  <br><sub>Редактор настроек: swin ui</sub>
</p>

<p align="center">
  <img src="https://raw.githubusercontent.com/SlyQFS/swin/main/docs/settings.png" width="760" alt="System Settings с размытием фона">
  <br><sub>System Settings · Wayland · Glass 80%</sub>
</p>

## Установка


- **Arch Linux:** [релиз](https://github.com/SlyQFS/swin/releases/latest).

  ```bash
  sudo pacman -U ./swin-*-x86_64.pkg.tar.zst
  ```

- **Debian / Ubuntu:** [релиз](https://github.com/SlyQFS/swin/releases/latest).

  ```bash
  sudo apt install ./swin_*_amd64.deb
  ```

- **Fedora:** [релиз](https://github.com/SlyQFS/swin/releases/latest)

  ```bash
  sudo dnf install ./swin-*.fc42.x86_64.rpm
  ```

## Сборка из исходников

  ```bash
  git clone https://github.com/SlyQFS/swin.git
  cd swin
  ./install.sh
  ~/.local/bin/swin ui
  ```

## Применение

 `swin ui` параметры изменяются стрелками, пробелом или Enter. S, чтобы сохранить.

| Команда | Действие |
| --- | --- |
| `swin status` | Проверить состояние интеграции |
| `swin config` | Показать настройки |
| `swin refresh` | Обновить ярлыки после установки приложений |
| `swin off` / `swin on` | Отключить или включить интеграцию |
| `swin diagnose` | Снять отчёт нагрузки за 20 секунд |

Настройка через терминал:

```bash
swin config dolphin_rate 100
swin config dolphin_speed 125
swin config settings_glass 1
swin config settings_opacity 80
```

## Удаление

Чтобы удалить интеграцию с сохранением профиля используйте  `swin uninstall` и удалите swin в пакетном менеджере.


## Лицензия

[GPL 3.0](LICENSE)
