<p align="center">
  <img src="docs/swin.svg" width="100%" style="aspect-ratio: 24/7" fetchpriority="high" alt="swin · розовая s поверх зачёркнутой k в kwin">
</p>

<p align="center">
  <strong>Прокрутка, анимации и размытие в KDE Plasma 6</strong><br>
  <a href="https://github.com/SlyQFS/swin/releases/latest"><img src="https://img.shields.io/github/v/release/SlyQFS/swin?style=flat-square&color=b6a3fe&label=release" alt="Release"></a>
  <img src="https://img.shields.io/badge/Plasma-6%20%7C%20Wayland-3daee9?style=flat-square" alt="Plasma 6 | Wayland">
  <img src="https://img.shields.io/badge/Qt-6.8%2B-41cd52?style=flat-square" alt="Qt 6.8+">
  <img src="https://img.shields.io/badge/packages-Arch%20%7C%20Debian%20%7C%20Fedora-6e7681?style=flat-square" alt="Arch | Debian | Fedora">
</p>

<p align="center">
  <a href="#arch">Arch Linux</a>　·　<a href="#deb">Debian / Ubuntu</a>　·　<a href="#fedora">Fedora</a>　·　<a href="#source">Сборка</a>　·　<a href="#terminal">Настройки</a>　·　<a href="#measure">Замеры</a>　·　<a href="#remove">Удаление</a>　·　<a href="https://github.com/SlyQFS/swin/releases">Релизы</a>
</p>

В **swin** частота анимаций Dolphin, отклик колеса в System Settings и размытие в System Monitor настраиваются отдельно. Изменения действуют только в выбранных приложениях. Компоновкой окон по-прежнему занимается KWin.

<a id="arch"></a>

## Установка

**Arch Linux · x86_64** &nbsp; Из [релизов GitHub](https://github.com/SlyQFS/swin/releases/latest) или локального каталога

```bash
sudo pacman -U ./swin-1.2.2-1-x86_64.pkg.tar.zst
swin install
swin ui
```

Команда `swin install` подключает ярлыки и службу текущего пользователя. При обновлении пакета достаточно `swin refresh`. Для перехода с локальной сборки сначала выполняется `~/.local/bin/swin uninstall`. Профиль сохраняется.

<details>
<summary><strong>Сборка пакета через makepkg</strong></summary>

В корне репозитория выполняются следующие команды. Первая обновляет систему и устанавливает инструменты сборки. Если Rust уже установлен через rustup, пакет `rust` можно исключить.

```bash
sudo pacman -Syu --needed base-devel rust
./package.sh -si
swin install
```

Без флагов `./package.sh` оставляет пакет в `packaging/arch/`. В архиве `swin-1.2.2-1.src.tar.gz` уже есть PKGBUILD и исходный архив. После распаковки в каталоге с PKGBUILD достаточно выполнить `makepkg -si` и `swin install`.

</details>

<a id="deb"></a>

**Debian / Ubuntu · amd64** &nbsp; Из [релизов GitHub](https://github.com/SlyQFS/swin/releases/latest)

```bash
sudo apt install ./swin_1.2.2_amd64.deb
swin install
swin ui
```

<details>
<summary><strong>Сборка пакета .deb</strong></summary>

В корне репозитория выполняется скрипт сборки на целевой версии Debian/Ubuntu (нужны `dpkg-deb`, Rust с поддержкой edition 2024, Cargo, C++20, pkg-config и заголовки Qt 6.8+ и KDE Frameworks 6):

```bash
./packaging/deb/build.sh
sudo apt install ./packaging/deb/out/swin_1.2.2_*.deb
swin install
```

Готовый пакет сохраняется в `packaging/deb/out/`.

</details>

<a id="fedora"></a>

**Fedora · x86_64** &nbsp; Из [релизов GitHub](https://github.com/SlyQFS/swin/releases/latest)

```bash
sudo dnf install ./swin-1.2.2-1.*.x86_64.rpm
swin install
swin ui
```

<details>
<summary><strong>Сборка пакета .rpm</strong></summary>

В корне репозитория выполняется скрипт сборки на целевой версии Fedora (нужны `rpm-build`, `cargo`, `gcc-c++`, `pkgconfig`, `qt6-qtbase-devel >= 6.8`, `qt6-qtdeclarative-devel` и `kf6-kwindowsystem-devel`):

```bash
./packaging/rpm/build.sh
sudo dnf install ./packaging/rpm/out/swin-1.2.2-*.rpm
swin install
```

Готовый пакет сохраняется в `packaging/rpm/out/`.

</details>

<a id="source"></a>

**Другие дистрибутивы Linux** &nbsp; Из постоянного каталога проекта в сеансе Plasma

```bash
./install.sh
~/.local/bin/swin ui
```

Для установки из исходников нужны Rust с поддержкой edition 2024, Cargo, C++20, pkg-config и заголовки Qt 6.8+ и KDE Frameworks 6. Повторный запуск `./install.sh` обновляет локальную сборку. Ссылка `~/.local/bin/swin` указывает на каталог проекта.

<details>
<summary><strong>Совместимость и ограничения</strong></summary>

- Сборка и работа проверены на Arch Linux x86_64 с Plasma 6 и Wayland. Для Arch Linux используется `pacman`, для Debian и Ubuntu доступен пакет `.deb`, для Fedora — `.rpm`. Другие дистрибутивы и архитектуры отдельно не проверялись.
- Нужны пользовательская служба systemd, Bash, Python 3 с curses, `kbuildsycoca6` и штатные пути приложений в `/usr/bin` и `/usr/share`. Системные файлы ярлыков остаются без изменений.
- Учитываются установленные приложения из списка ниже. После установки нового приложения выполняется `swin refresh`. Приложения из Flatpak и AppImage не подключаются.
- Для Glass нужны тёмная палитра, прозрачная поверхность окна и эффект Blur в KWin. Принудительная непрозрачность всего окна в правилах KWin влияет и на текст. Встроенные страницы Qt Widgets могут рисовать собственный фон.
- Путь к домашнему каталогу должен быть без пробелов, двоеточий и специальных символов оболочки. Для запуска из терминала `~/.local/bin` ставится перед `/usr/bin` в `PATH`.
- При обновлении Qt и Plasma может измениться структура QML. На время пересборки интеграция отключается командой `swin off`. Для возврата используются `swin refresh` и `swin on`.

</details>

<a id="terminal"></a>

## Настройки

Команда **`swin ui`** открывает редактор. Стрелки выбирают строку и значение, <kbd>Space</kbd> переключает параметр, <kbd>S</kbd> сохраняет изменения. **Новые параметры применяются при следующем запуске процесса.** Если Dolphin остался в фоне, новый профиль загрузится после полного выхода из приложения или следующего входа в Plasma.

<p align="center">
  <img src="docs/terminal.svg" width="100%" style="aspect-ratio: 120/77" alt="Редактор swin. В разделе Dolphin выбрана скорость анимаций 100%. Переключатели Glass blur расположены в разделах System Settings и System Monitor.">
</p>

<details>
<summary><strong>Клавиши редактора</strong></summary>

| Клавиша | Действие |
| :--- | :--- |
| <kbd>Enter</kbd> | Ввод числа. В разделе Plasma session сразу переключает службу или автозапуск. |
| <kbd>A</kbd> | Автовыбор частоты или расстояния прокрутки. |
| <kbd>I</kbd> | Возврат к общей частоте Qt Widgets в Dolphin. |
| <kbd>O</kbd> | Штатная прокрутка в строке Table scrolling. |
| <kbd>U</kbd> | Отмена правки в выбранной строке. |
| <kbd>R</kbd> | Показ заводских значений. Для записи требуется <kbd>S</kbd>. |
| <kbd>Home</kbd> / <kbd>End</kbd> | Переход к началу или концу списка. |
| <kbd>Esc</kbd> / <kbd>Q</kbd> | Отмена ввода или выход. Повторное <kbd>Q</kbd> отменяет несохранённые изменения. |

В Linux TTY редактор использует символы ASCII.

</details>

### Dolphin

**Animation rate** задаёт частоту анимаций Qt Widgets в Dolphin. При 100 Гц целевой интервал составляет 10 мс. **Animation speed** меняет длительность переходов. При 125% анимация длиной 400 мс занимает 320 мс. Режим монитора и число строк за шаг колеса сохраняются.

```bash
swin config dolphin_rate 100
swin config dolphin_speed 125
```

Значение `dolphin_rate inherit` возвращает общую частоту. В Kate, Ark, Konsole и Gwenview используется настройка `rate`. В режиме `auto` частота берётся с экрана активного окна.

<a id="monitor"></a>

### System Settings и System Monitor

У каждого приложения есть собственный переключатель **Glass blur**. Параметр **Glass opacity** меняет непрозрачность фона. Текст и элементы управления сохраняют яркость. При 100% модуль размытия не загружается.

```bash
swin config settings_glass 1
swin config settings_opacity 80
swin config monitor_glass 1
swin config opacity 80
```

Чтобы убрать размытие только в настройках, достаточно `swin config settings_glass 0`. Для монитора используется `swin config monitor_glass 0`. Прокрутка и сохранённые значения непрозрачности остаются без изменений.

<p align="center">
  <img src="docs/settings.png" width="100%" style="aspect-ratio: 8/5" alt="Окно Quick Settings на розовом фоне. За боковой панелью и основной страницей видна та же размытая волна.">
  <br><sub>System Settings · Wayland · Glass 80%</sub>
</p>

В **System Settings** плавная прокрутка работает в категориях, Quick Settings и на поддерживаемых страницах Kirigami. В **System Monitor** строка **Table scrolling** задаёт время движения, **Wheel distance** регулирует расстояние за шаг колеса. При смене направления движение продолжается с текущей позиции. После остановки списка обработчик кадров отключается.

<details>
<summary><strong>Профили System Monitor и комбинация Meta+Esc</strong></summary>

`swin config monitor` показывает сочетание параметров **Smooth timing** и **Glass blur**. Сохраняется совместимость с четырьмя профилями.

| Профиль | Анимации и колесо | Фон |
| :--- | :--- | :--- |
| `both` | Smooth и Scroll | Glass |
| `low` | Smooth и Scroll | Штатный |
| `glass` | Qt | Glass |
| `stock` | Qt | Штатный |

```bash
swin config monitor both
swin config monitor_duration 150
swin config monitor_step auto
swin config table_background glass
```

В режиме `auto` расстояние за щелчок зависит от системной настройки числа строк. Команда `swin config monitor_duration off` возвращает штатную прокрутку. Параметр `table_background` переключает неподвижный фон таблицы и чередование строк KDE. Выделение и подсветка под курсором сохраняются. Жестами тачпада и прокруткой с модификаторами управляет Qt.

Для меню Plasma, KRunner и стандартного сочетания <kbd>Meta</kbd> + <kbd>Esc</kbd> устанавливаются ярлыки в каталогах `applications` и `kglobalaccel`. Пользовательские привязки сохраняются. Для обновления кэша сочетаний может потребоваться новый вход в Plasma.

</details>

<details>
<summary><strong>Все параметры и разовые переопределения</strong></summary>

| Ключ | По умолчанию | Значения |
| :--- | :--- | :--- |
| `smooth` | `1` | Анимации Qt Widgets, `1` или `0`. |
| `rate` | `auto` | Автовыбор при смене экрана или частота от 24 до 500 Гц. |
| `dolphin_rate` | `inherit` | Общая частота Qt Widgets, `auto` или 24–500 Гц. |
| `dolphin_speed` | `100` | Скорость анимаций Dolphin, 50–200%. |
| `settings_glass` | `0` | Размытие в System Settings, `1` или `0`. |
| `settings_opacity` | `80` | Непрозрачность фона System Settings, 65–100%. |
| `scroll` | `1` | Прокрутка в System Settings, `1` или `0`. |
| `duration` | `120` | System Settings, от 85 до 160 мс. |
| `monitor_smooth` | `1` | Плавные анимации и прокрутка в System Monitor, `1` или `0`. |
| `monitor_glass` | `1` | Размытие в System Monitor, `1` или `0`. |
| `monitor_duration` | `150` | System Monitor, от 85 до 160 мс или `off`. |
| `monitor_step` | `auto` | Расстояние за щелчок колеса в System Monitor, от 15 до 150 px или `auto`. |
| `opacity` | `90` | Непрозрачность фона System Monitor от 65 до 100%. |
| `table_background` | `glass` | Неподвижный фон `glass` или штатные строки `native`. |

`swin config` выводит все значения. Для одного параметра используется `swin config duration`. Для записи указывается новое значение, например `swin config duration 105`. Команда `swin config reset` записывает стандартные значения.

Путь к файлу выводится командой `swin config path`. По умолчанию используется `~/.config/swin/settings.conf`. Учитывается абсолютный путь в `XDG_CONFIG_HOME`. Предыдущая версия сохраняется в `settings.conf.bak`.

Переменные окружения действуют в пределах одного запуска. Каждая строка ниже запускает отдельный процесс.

```bash
SLY_RATE=144 ~/.local/bin/dolphin
SLY_SMOOTH=0 ~/.local/bin/kate
SLY_DURATION=105 ~/.local/bin/systemsettings
SLY_SCROLL=0 ~/.local/bin/systemsettings
SLY_SETTINGS_GLASS=1 SLY_SETTINGS_OPACITY=80 ~/.local/bin/systemsettings
SLY_MONITOR_GLASS=0 ~/.local/bin/plasma-systemmonitor
SLY_QUICK_MODE=both SLY_DURATION=140 ~/.local/bin/plasma-systemmonitor
SLY_OPACITY=80 ~/.local/bin/plasma-systemmonitor
SLY_DISABLE=1 ~/.local/bin/dolphin
```

</details>

## Как работает swin

При входе в Plasma пользовательская служба **swin.service** создаёт файл `$XDG_RUNTIME_DIR/swin/ready` и завершает работу. Состояние `active (exited)` штатное. Постоянный фоновый процесс для swin не требуется.

Ярлык вызывает обёртку в `~/.local/bin`. Если сеанс активен, загрузчик на Rust читает профиль, выбирает библиотеки и передаёт их приложению через `LD_PRELOAD`. Для уже заданного стороннего `LD_PRELOAD` подключение пропускается. Прямой вызов `/usr/bin/systemsettings` обходит обёртку.

- **Smooth** меняет интервал анимаций Qt Widgets и масштабирует их длительность в Dolphin.
- **Scroll** рассчитывает траекторию списка по событиям колеса и применяет очередное смещение перед кадром Qt Quick.
- **Glass** делает прозрачными фоновые слои и запрашивает размытие в KWin через KWindowEffects. В System Monitor отдельно обрабатываются карточки Overview и фон таблиц.

Расчёты выполняются на Rust, с Qt взаимодействует C++, редактор настроек и установка ярлыков написаны на Python.

<details>
<summary><strong>Файлы, запуск и восстановление</strong></summary>

| Команда | Действие |
| :--- | :--- |
| `swin status` | Состояние сеанса, автозапуска и ярлыков |
| `swin start` / `swin stop` | Включение или отключение до конца сеанса |
| `swin on` / `swin off` | Переключение сеанса и автозапуска |
| `swin refresh` | Обновление ярлыков с сохранением автозапуска |

Системный пакет (`pacman`, `.deb` или `.rpm`) управляет `/usr/bin/swin`, каталогом `/usr/lib/swin` и службой `/usr/lib/systemd/user/swin.service`. При сборке из исходников служба устанавливается в пользовательский каталог systemd.

Ярлыки записываются в `$XDG_DATA_HOME` (обычно `~/.local/share`). Настройки и дополнение к `plasma-dolphin.service` находятся в `$XDG_CONFIG_HOME` (обычно `~/.config`). Учитываются абсолютные пути. Перед сменой этих каталогов интеграцию следует удалить в старом окружении командой `swin uninstall`, затем установить в новом через `swin install`.

В `~/.local/lib/sly-*` хранятся списки установленных файлов и контрольные суммы. При конфликте с пользовательским ярлыком установка останавливается.

</details>

<a id="measure"></a>

## Плавность при 100 Гц

При сравнении версий **1.1.1** и **1.2.0** в шести сценариях 95% интервалов между смещениями списка укладывались в 10 мс. Разницу лучше видно по редким паузам. В таблице приведена доля интервалов длиннее 15 мс.

| Сценарий | 1.1.1 | 1.2.0 |
| :--- | ---: | ---: |
| Quick Settings, разворот на каждом шаге | 2,24% | 1,59% |
| Категории System Settings | 0,00% | 0,00% |
| Processes, обычная прокрутка | 0,69% | 0,69% |
| Processes, быстрая прокрутка | 0,64% | 0,58% |
| Dolphin, колесо | 0,05% | 0,00% |
| Dolphin, непрерывная анимация | 0,00% | 0,05% |

<details>
<summary><strong>Условия сравнения и диагностика</strong></summary>

64 запуска в изолированном сеансе KWin Wayland на Radeon RX 9070 XT, виртуальный экран 1920 × 1080 при 100,04 Гц. В каждом режиме выполнено по четыре прогона. Для Qt Quick дополнительно проверен режим без Glass. В таблице показана новая версия с Glass 80% в обоих системных приложениях. В прежней версии System Settings использовалось правило KWin с непрозрачностью окна 90%, в System Monitor работал Glass 80%.

Для каждого кадра сопоставлены позиция списка и время показа по Wayland `wp_presentation`. Единственная длинная пауза за 1 986 интервалов непрерывной анимации Dolphin в 1.2.0 заняла 20 мс. При быстрой прокрутке Processes время от отрисовки до показа выросло с 14,71 до 16,72 мс, отклик на смену направления составил 19,32 мс против 19,59 мс. Аппаратная задержка мыши и экрана в замеры не входит.

Команда `swin diagnose` собирает показатели работающих приложений за 20 секунд. Путь к отчёту выводится первой строкой.

- `process.csv` содержит загрузку CPU и RAM по PSS, с пропорциональным учётом общих страниц.
- `graphics.csv` показывает среднюю загрузку графического движка и видеопамять по процессам. Память считывается в конце замера. Общие буферы могут учитываться у нескольких клиентов.
- `engines.csv` содержит данные движков DRM, `gpu.csv` показывает доступные датчики всей видеокарты. Набор счётчиков зависит от драйвера.

Для проверки физического колеса используется `swin mouse`. Перед запуском System Settings должен быть закрыт. Запись завершается при закрытии тестового окна.

Каталог по умолчанию для пакетной установки находится в `~/.local/state/swin/reports`. Учитываются `XDG_STATE_HOME` и `SWIN_REPORTS`. Для локальной сборки также используется соседняя с деревом проектов папка `System/Reports`, если она существует.

</details>

<a id="remove"></a>

## Отключение и удаление

Для временного отключения в текущем сеансе достаточно `swin stop` и перезапуска приложения. Команда `swin start` возвращает действие настроек.

```bash
swin uninstall
```

Команда снимает пользовательскую интеграцию и сохраняет профиль. При локальной установке она выполняется до удаления исходников. При пакетной установке сначала отключаются все использующие swin профили, затем выполняется `sudo pacman -R swin` (Arch Linux), `sudo apt remove swin` (Debian/Ubuntu) или `sudo dnf remove swin` (Fedora).

<details>
<summary><strong>Разработка и тесты</strong></summary>

`./swin build` запускает тесты Rust и собирает три модуля. Временный домашний каталог используется в сценариях установки и настройки. Тесты Qt проверяют движение списков и таблиц, обработку ввода, прозрачность и смену палитры.

```bash
./swin build
./tests/preferences
./tests/terminal
./tests/shortcut
./tests/diagnostics
./tests/dolphin ./target/release/libsly_smooth.so
./tests/scroll
./tests/glass
./tests/install
./tests/package
```

Для `./tests/package` требуется собранный пакет. После изменения упакованных файлов контрольная сумма в `packaging/arch/PKGBUILD` обновляется по выводу `./package.sh -g`.

Тесты Wayland требуют wayland-scanner и приватных заголовков Qt. Перед запуском соответствующее приложение должно быть закрыто. В режиме `legacy` используются текущие Smooth и Glass без новой прокрутки. Переменная `TRACE=1` добавляет время показа и позицию каждого кадра.

```bash
WHEEL=fast ./bench/monitor legacy both
GUARDS=1 ./bench/settings scroll
DUAL=1 WHEEL=1 ./bench/settings scroll
SIDE=1 DUAL=1 WHEEL=1 ./bench/settings scroll
```

</details>
