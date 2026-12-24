<p align="center">
  <strong>English</strong> |
  <a href="docs/README.zh-CN.md">简体中文</a> |
  <a href="docs/README.zh-TW.md">繁體中文</a> |
  <a href="docs/README.ar.md">العربية</a> |
  <a href="docs/README.fr.md">Français</a> |
  <a href="docs/README.ru.md">Русский</a> |
  <a href="docs/README.es.md">Español</a>
</p>

# Default Browser Switcher

![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0078D6?style=flat-square)
![Framework](https://img.shields.io/badge/UI-Qt%206%20(C%2B%2B17)-41CD52?style=flat-square)
![Languages](https://img.shields.io/badge/Languages-7%20(incl.%20RTL)-2563EB?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-0F172A?style=flat-square)

A lightweight, native Windows desktop application built with C++17 and Qt 6 that switches your Windows default HTTP/HTTPS browser using managed browser shortcuts (`.lnk`) — including multi-profile Chromium (`--user-data-dir` / `--profile-directory`), Firefox (`-P` / `-profile`), and any desktop browser — **without requiring administrator privileges** and **without modifying Windows `UserChoice` hashes**.

<p align="center">
  <img src="docs/images/preview-en.png" alt="Default Browser Switcher UI Preview (English)" width="880">
</p>

---

## Key Features

- **Built-in Shortcut Library**: Manages imported and newly created `.lnk` browser shortcuts inside a dedicated local library (`shortcuts/`), independent of your Desktop files.
- **Groups & Remarks**: Organize browser shortcuts into custom groups with optional group remarks and per-shortcut notes; empty notes are hidden automatically.
- **Custom Display Names & Inline Rename**: Decouple display names from `.lnk` filenames; double-click any shortcut title (in the list or detail header) to rename smoothly in place.
- **In-App Shortcut Creator**: Create or edit `.lnk` shortcuts directly in the app, auto-discover installed desktop browsers, sync `--user-data-dir` / `-profile` flags bidirectionally, pick custom icons, and inspect the live HKCU registry command preview.
- **No-Admin HKCU Redirection (Windows 11 24H2 Ready)**: Writes only to `HKCU\Software\Classes\<ProgId>\shell\open\command` for your active HTTP/HTTPS ProgId without touching `UserChoice` or `HKLM`, and automatically backs up previous registry state for one-click restoration.
- **Safety Checks**: Detects AppX/Store handlers, `DelegateExecute` blockers, external unmanaged overrides, and state tampering before applying changes.
- **System Tray Quick Switch**: Optional minimize-to-tray with a grouped tray menu to switch active profiles or restore the system default in one click.
- **7 Built-in Languages (with RTL Support)**: English, Simplified Chinese (`zh_CN`), Traditional Chinese (`zh_TW`), Arabic (`ar`, full right-to-left mirrored UI), French (`fr`), Russian (`ru`), and Spanish (`es`). Defaults to the Windows primary UI language and automatically falls back to English for unsupported locales, with instant live switching from the status bar.

---

## Quick Start (Portable Release)

1. Download `DefaultBrowserSwitcher-v1.1.0-win64-portable.zip` from the [GitHub Releases](https://github.com/Alice-255A/DefaultBrowserSwitcher/releases) page.
2. Verify the download against `SHA256SUMS.txt` if desired, then extract the archive to any folder.
3. Run `DefaultBrowserSwitcher.exe`.
4. Click **+ New Shortcut** or **Import Shortcut** (or drag and drop `.lnk` files onto the window), then click **Set as Default Browser** (or double-click a shortcut card).
5. Click **Restore Default** at any time to cleanly roll back the HKCU override and restore your original system handler.

---

## How It Works

Windows 10/11 protects `UserChoice` / `UserChoiceLatest` hashes against programmatic modification. Instead of breaking `UserChoice`, Default Browser Switcher:

1. Reads the currently registered default HTTP and HTTPS ProgIds (e.g., `ChromeHTML`, `MSEdgeHTM`, `FirefoxURL-...`).
2. Verifies that the active ProgId is a desktop browser handler (not an AppX protocol and not blocked by `DelegateExecute`).
3. Backs up the existing `HKCU\Software\Classes\<ProgId>\shell\open\command` key/value metadata into `chrome-default.state.json`.
4. Writes the target command tailored to the browser engine:
   - **Chromium-based** (Chrome, Edge, Brave, Vivaldi, Opera, etc.): `"<exe>" <args> --single-argument %1`
   - **Firefox / Gecko**: `"<exe>" <args> -url "%1"`
   - **Generic desktop browsers**: `"<exe>" <args> "%1"`
5. Calls `SHChangeNotify(SHCNE_ASSOCCHANGED, ...)` so Windows applies the new handler immediately.

> **Note**: Because Windows shares ProgIds such as `ChromeHTML` across `http`, `https`, and local `.html` files, those file associations will also open in the selected profile while redirection is active. Click **Restore Default** to revert cleanly.

---

## Building from Source

### Prerequisites

- Windows 10/11 (x64)
- **Qt 6.8+** with **MinGW 64-bit** toolchain (`qmake`, `lrelease`, `windeployqt`, `mingw32-make`, GCC 13+)

### Compile Translations, Build & Package

```powershell
# Point to your local Qt6 MinGW installation (or add both bin directories to PATH)
$env:QT6_MINGW_ROOT = "C:\Qt\6.8.3\mingw_64"
$env:MINGW_BIN      = "C:\Qt\Tools\mingw1310_64\bin"

# Full Release build, deployment into dist/, and portable ZIP packaging
.\scripts\deploy.ps1 -Version 1.1.0 -CreateZip
```

### Run Automated Unit Tests

```powershell
$env:PATH = "$env:MINGW_BIN;$env:QT6_MINGW_ROOT\bin;" + $env:PATH
.\build-release\tests\release\tst_core.exe
```

---

## Command-Line Options

| Option | Description |
| --- | --- |
| `--data-dir <directory>` | Override the directory storing `browser-switcher.config.json`, `chrome-default.state.json`, and `shortcuts/`. |
| `--lang <code>` | Temporarily override UI language (`auto`, `en`, `zh_CN`, `zh_TW`, `ar`, `fr`, `ru`, `es`). |
| `--smoke` | Initialize the UI and exit automatically (for automated smoke verification). |
| `--screenshot <file>` | Render the main window, save a PNG screenshot to `<file>`, and exit. |

---

## License

This project is licensed under the [MIT License](LICENSE).
