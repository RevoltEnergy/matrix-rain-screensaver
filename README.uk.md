# Matrix Rain

Цифровий дощ із катакани. Символи мають три розміри, мерехтять під час падіння й залишають за собою неоново-зелений слід. Це незалежна заставка, натхненна цифровим дощем із фільму «Матриця».

![Перегляд Matrix Rain із зеленими потоками катакани трьох розмірів](docs/matrix-rain.gif)

[Завантажити готові збірки](https://github.com/RevoltEnergy/matrix-rain-screensaver/releases/latest) · [English](README.md) · [Ліцензія MIT](LICENSE)

Заставкою можна користуватися й робити власні версії за ліцензією MIT. Внески до проєкту вітаються.

## macOS

Розпакуй `Matrix-Rain-macOS-universal.zip`, відкрий у Finder **Matrix Rain.saver** і підтвердь встановлення для свого користувача. У macOS Tahoe вибери **Системні параметри → Шпалери → Заставка → Власна → Інші → Matrix Rain**. Задай час бездіяльності до запуску. Якщо дисплей вимикається раніше, збільш час до вимкнення в розділі **Екран блокування**.

Збірка підписана локально, без нотаризації Apple. Якщо macOS блокує завантажений пакет, збери його з вихідного коду командою `./macos/build.sh` і відкрий результат у папці `build/`.

## Windows 10/11 x64

Розпакуй `Matrix-Rain-Windows-x64.zip` у папку, де файл залишатиметься. Клацни правою кнопкою на **Matrix Rain.scr** і вибери **Встановити** (*Install*). У Windows 11 цей пункт може бути під **Показати додаткові параметри**. У параметрах заставки вибери **Matrix Rain**, вкажи час очікування й натисни **Застосувати**. Для перевірки натисни **Перегляд**.

Якщо пункту встановлення немає, відкрий PowerShell у розпакованій папці:

```powershell
rundll32.exe desk.cpl,InstallScreenSaver "$((Resolve-Path '.\Matrix Rain.scr').Path)"
```

Якщо замість катакани з’являються квадрати, додай **Japanese Supplemental Fonts** у додаткових компонентах Windows.

### SmartScreen у Windows 11

Windows може показати **ОС Windows захистила цей ПК**, оскільки завантажений `.scr` не має цифрового підпису й усталеної репутації в SmartScreen. [Документація Microsoft](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation)

Завантаж файл із [GitHub Releases](https://github.com/RevoltEnergy/matrix-rain-screensaver/releases/latest). Для перевірки виконай у PowerShell `Get-FileHash -Algorithm SHA256 -LiteralPath '.\Matrix-Rain.scr'` і порівняй результат із SHA-256 для цього файлу на сторінці релізу. Якщо Windows блокує завантажений файл, можна [зібрати заставку з вихідного коду](#збірка-з-вихідного-коду).

## Linux

Вибери архів `Matrix-Rain-Linux-x86_64.tar.gz` або `Matrix-Rain-Linux-aarch64.tar.gz` за результатом `uname -m`. У Debian або Ubuntu встанови бібліотеки й шрифт, потім запусти програму з розпакованої папки:

```sh
sudo apt install libx11-6 libxft2 fonts-noto-cjk
./matrix-rain --fullscreen
```

Заставку можна запустити у вікні командою `./matrix-rain`. Будь-яка клавіша або клік закриває її. У Wayland ручний запуск потребує XWayland. Для автоматичного запуску нижче потрібен **сеанс X11**.

1. Встанови й запусти XScreenSaver, потім відкрий `xscreensaver-settings` (на старих версіях — `xscreensaver-demo`). Якщо файлу `~/.xscreensaver` ще немає, зміни будь-яке налаштування, щоб програма його створила.
2. Виконай `install -Dm755 matrix-rain "$HOME/.local/bin/matrix-rain"`.
3. Додай рядок у наявний список `programs:` у файлі `~/.xscreensaver`. Заміни `/home/you` на абсолютний шлях до своєї домашньої папки. Збережи символи продовження в кінці рядка.

   ```text
   "Matrix Rain"  /home/you/.local/bin/matrix-rain -root \n\
   ```

4. Знову відкрий налаштування, вибери **Matrix Rain** і режим однієї заставки. Задай час запуску та за потреби додай `xscreensaver` до автозапуску сеансу.

## Видалення

- **Windows**. У параметрах заставки вибери **(Немає)** або іншу заставку й натисни **Застосувати**. Потім видали `.scr` із папки, де він зберігається.
- **macOS**. Вибери іншу заставку в системних параметрах. Якщо встановлював Matrix Rain для свого користувача, перемісти **Matrix Rain.saver** із `~/Library/Screen Savers/` у Кошик.
- **Linux**. Якщо налаштовував автозапуск у XScreenSaver, вибери іншу заставку й видали доданий рядок Matrix Rain із `~/.xscreensaver`. Видали файл `~/.local/bin/matrix-rain`, якщо копіював його туди. Для ручного запуску достатньо видалити розпаковані файли.

## Збірка з вихідного коду

Виконай одну з команд у корені репозиторію. Готовий файл з’явиться в `build/`.

- macOS з інструментами Xcode — `./macos/build.sh`.
- Windows x64 з MinGW-w64 — `./windows/build.sh`.
- Linux із C-компілятором, `pkg-config` та заголовками X11 і Xft — `./linux/build.sh`.

Назви пакунків для компіляції є в [англійській інструкції](README.md#build-from-source).
