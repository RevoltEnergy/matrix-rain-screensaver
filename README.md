# Matrix Rain

Falling katakana, Latin letters, digits, and punctuation in three font sizes, with flickering characters, pale green leading glyphs, and fading neon trails. The graphical screen savers also mirror some glyphs. An independent screensaver inspired by the digital rain effect in The Matrix. The animation is generated locally.

![Matrix Rain preview showing green katakana, Latin letters, digits, punctuation and mirrored glyphs](docs/matrix-rain.gif)

[Downloads](https://github.com/RevoltEnergy/matrix-rain-screensaver/releases/latest) · [Інструкція українською](README.uk.md) · [MIT license](LICENSE)

| Platform | File | Mode |
| --- | --- | --- |
| macOS 13+ | `Matrix-Rain-macOS-universal.zip` | System screen saver on Apple Silicon and Intel |
| Windows 10/11 x64 | `Matrix-Rain-Windows-x64.zip` | System screen saver |
| Linux x86-64 and ARM64 | `Matrix-Rain-Linux-x86_64.tar.gz` or `Matrix-Rain-Linux-aarch64.tar.gz` | XScreenSaver on X11 or a standalone window |

Use, fork, or adapt Matrix Rain under the MIT license. Contributions are welcome.

## macOS

1. Unzip the archive and open **Matrix Rain.saver** in Finder. Install it for your user when prompted.
2. On macOS Tahoe, go to **System Settings → Wallpaper → Screen Saver → Custom → Other** and select **Matrix Rain**. On earlier systems, look for **Screen Saver** or **Desktop & Screen Saver**.
3. Set the idle time for the screen saver. Set the display to turn off after that interval if you want to see the animation.

The macOS bundle is ad-hoc signed. Apple notarization is unavailable for this release. If macOS blocks the downloaded bundle, build it locally with `./macos/build.sh` and open the result in `build/`.

[macOS Screen Saver settings](https://support.apple.com/en-au/guide/mac-help/mchlp1227/mac)

## Windows

1. Unzip the archive into a folder you plan to keep. Right-click **Matrix Rain.scr**, choose **Show more options** if necessary, then select **Install**.
2. In **Screen Saver Settings**, select **Matrix Rain**, set **Wait**, and click **Apply**. Use **Preview** to test.
3. If the context menu is unavailable, use the following in PowerShell, run from the extracted folder.

```powershell
rundll32.exe desk.cpl,InstallScreenSaver "$((Resolve-Path '.\Matrix Rain.scr').Path)"
```

If you see boxes in place of katakana, add **Japanese Supplemental Fonts** in Windows Optional Features.

[Microsoft's screen-saver installation command](https://learn.microsoft.com/en-us/windows/win32/devnotes/scrnsave-exe)

### Windows 11 SmartScreen

Windows may display **Windows protected your PC** because the downloaded `.scr` is an unsigned executable without established SmartScreen reputation. [Microsoft’s SmartScreen documentation](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation)

Download the file from [GitHub Releases](https://github.com/RevoltEnergy/matrix-rain-screensaver/releases/latest). To check it, run `Get-FileHash -Algorithm SHA256 -LiteralPath '.\Matrix-Rain.scr'` in PowerShell and compare the output with the SHA-256 digest for that asset on the release page. If Windows blocks the download, you can [build from source](#build-from-source).

## Linux

The provided binaries are built on Debian 12. Use the archive for the architecture shown by `uname -m`. On Debian or Ubuntu install the runtime libraries and font:

```sh
sudo apt install libx11-6 libxft2 fonts-noto-cjk
./matrix-rain
./matrix-rain --fullscreen
```

Press a key or click the window to exit. A Wayland session can run the standalone animation if XWayland is available. The instructions below apply to an **X11 session**. Keep your desktop's normal lock screen on Wayland.

### Run automatically with XScreenSaver on X11

1. Install and start XScreenSaver. Open `xscreensaver-settings` (or `xscreensaver-demo` on older releases). Change and apply a setting if needed to generate `~/.xscreensaver`.
2. Copy the binary into a stable location with `install -Dm755 matrix-rain "$HOME/.local/bin/matrix-rain"`.
3. In `~/.xscreensaver`, insert this as an entry inside the existing `programs:` list. Replace `/home/you` with the absolute path to your home directory. Keep the continuation at the end of the line.

   ```text
   "Matrix Rain"  /home/you/.local/bin/matrix-rain -root \n\
   ```

4. Reopen settings, select **Matrix Rain**, then select the option to run only one screen saver. Set the idle time and add `xscreensaver` to Login/Startup Applications if it does not already start with your session.

[XScreenSaver manual](https://manpages.debian.org/unstable/xscreensaver/xscreensaver.1.en.html)

## Animation settings

- **macOS**. Select Matrix Rain in System Settings, open **Options**, and choose **Save** to keep your changes.
- **Windows**. Select Matrix Rain in **Screen Saver Settings**, open **Settings**, and choose **OK** to keep your changes.
- **Linux**. Open a terminal in the extracted folder containing `matrix-rain` and run the command below. For XScreenSaver, add the same flags after `-root` in the Matrix Rain entry in `~/.xscreensaver`.

```sh
./matrix-rain --fullscreen --speed 140 --density 65 --color 28B7FF
```

Speed ranges from 25% to 300%. Density ranges from 25% to 150% and changes both the number of streams and the length of their trails. Color accepts any six-digit RGB hex value. The defaults are 100% speed, 100% density, and neon green (`64FF1F`). Use **Reset** in the macOS or Windows dialog, or omit the flags on Linux, to restore the defaults.

## Uninstall

- **Windows**. In Screen Saver Settings, select **(None)** or another screen saver and click **Apply**. Then delete the installed `.scr` from the folder where you kept it.
- **macOS**. Select another screen saver in System Settings, then move **Matrix Rain.saver** from `~/Library/Screen Savers/` to the Trash if it was installed for your user.
- **Linux**. If you configured XScreenSaver, select another screen saver and remove the Matrix Rain entry you added to `~/.xscreensaver`. Remove the copy at `~/.local/bin/matrix-rain` if you installed it there. For standalone use, delete the extracted files.

## Build from source

Run the relevant command from the repository root. Results go into `build/`.

| Platform | Prerequisites | Command |
| --- | --- | --- |
| macOS | Xcode command-line tools | `./macos/build.sh` |
| Windows x64 | MinGW-w64 compiler and resource compiler, with the `x86_64-w64-mingw32-` prefix | `./windows/build.sh` |
| Linux | C compiler, pkg-config, and X11/Xft headers | `./linux/build.sh` |

On Debian or Ubuntu the Windows cross compiler is available as `gcc-mingw-w64-x86-64` and `binutils-mingw-w64-x86-64`. The Linux build dependencies are `build-essential pkg-config libx11-dev libxft-dev`. On macOS, `./matrix.zsh` also runs the terminal version.
