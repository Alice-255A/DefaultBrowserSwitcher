<p align="center">
  <a href="../README.md">English</a> |
  <a href="README.zh-CN.md">简体中文</a> |
  <a href="README.zh-TW.md">繁體中文</a> |
  <a href="README.ar.md">العربية</a> |
  <a href="README.fr.md">Français</a> |
  <strong>Русский</strong> |
  <a href="README.es.md">Español</a>
</p>

# Default Browser Switcher

![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0078D6?style=flat-square)
![Framework](https://img.shields.io/badge/UI-Qt%206%20(C%2B%2B17)-41CD52?style=flat-square)
![Languages](https://img.shields.io/badge/Languages-7%20(incl.%20RTL)-2563EB?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-0F172A?style=flat-square)

Лёгкое нативное приложение для Windows на C++17 и Qt 6, позволяющее переключать браузер по умолчанию для ссылок HTTP/HTTPS с помощью управляемых ярлыков (`.lnk`) — включая несколько профилей Chromium (`--user-data-dir` / `--profile-directory`), Firefox (`-P` / `-profile`) и любые другие десктопные браузеры — **без прав администратора** и **без изменения хешей `UserChoice` в Windows**.

<p align="center">
  <img src="images/preview-en.png" alt="Интерфейс Default Browser Switcher" width="880">
</p>

---

## Основные возможности

- **Встроенная библиотека ярлыков**: импортированные и созданные `.lnk`-файлы хранятся во внутреннем каталоге (`shortcuts/`) независимо от Рабочего стола.
- **Группы и заметки**: распределяйте ярлыки по пользовательским группам с заметками для групп и отдельных профилей; пустые заметки скрываются автоматически.
- **Пользовательские названия и встроенное переименование**: отображаемое имя не зависит от имени файла `.lnk`; двойной клик по названию позволяет переименовать элемент прямо на месте.
- **Создание ярлыков внутри программы**: автопоиск установленных браузеров, двусторонняя синхронизация `--user-data-dir` / `-profile`, выбор значка и предпросмотр команды реестра HKCU в реальном времени.
- **Безопасное перенаправление только через HKCU (совместимо с Windows 11 24H2)**: изменяется только `HKCU\Software\Classes\<ProgId>\shell\open\command` с полной резервной копией и откатом в один клик.
- **Проверки безопасности**: определение Store AppX-протоколов, обработчиков `DelegateExecute`, сторонних переопределений и внешнего изменения состояния.
- **Быстрое переключение из трея**: сворачивание в системный трей с группированным меню выбора профиля.
- **7 встроенных языков (включая RTL для арабского)**: английский, упрощённый китайский, традиционный китайский, арабский (полное зеркалирование справа налево), французский, русский и испанский; автоопределение языка системы с откатом к английскому и мгновенное переключение без перезапуска.

---

## Быстрый старт (портативная сборка)

1. Скачайте `DefaultBrowserSwitcher-v1.1.0-win64-portable.zip` со страницы [GitHub Releases](https://github.com/Alice-255A/DefaultBrowserSwitcher/releases).
2. При желании проверьте контрольную сумму по `SHA256SUMS.txt` и распакуйте архив.
3. Запустите `DefaultBrowserSwitcher.exe`.
4. Нажмите **+ Новый ярлык** или **Импорт ярлыка** (или перетащите `.lnk`-файлы в окно), затем нажмите **Сделать браузером по умолчанию**.
5. Нажмите **Сбросить по умолчанию** в любой момент, чтобы полностью удалить переопределение HKCU и вернуть системный обработчик.

---

## Принцип работы

1. Считывает текущие `ProgId` по умолчанию для протоколов `http` и `https` (например, `ChromeHTML`, `MSEdgeHTM`, `FirefoxURL-...`).
2. Проверяет, что выбран классический десктопный браузер (не AppX и без блокирующего `DelegateExecute`).
3. Сохраняет исходное состояние `HKCU\Software\Classes\<ProgId>\shell\open\command` в `chrome-default.state.json`.
4. Записывает команду запуска с учётом движка браузера:
   - **Chromium**: `"<exe>" <args> --single-argument %1`
   - **Firefox / Gecko**: `"<exe>" <args> -url "%1"`
   - **Прочие браузеры**: `"<exe>" <args> "%1"`
5. Уведомляет систему через `SHChangeNotify(SHCNE_ASSOCCHANGED, ...)` для немедленного применения.

---

## Сборка из исходного кода

### Требования

- Windows 10/11 (x64)
- **Qt 6.8+** и инструментарий **MinGW 64-bit** (`qmake`, `lrelease`, `windeployqt`, `mingw32-make`)

### Сборка и упаковка

```powershell
$env:QT6_MINGW_ROOT = "C:\Qt\6.8.3\mingw_64"
$env:MINGW_BIN      = "C:\Qt\Tools\mingw1310_64\bin"

.\scripts\deploy.ps1 -Version 1.1.0 -CreateZip
```

### Запуск модульных тестов

```powershell
$env:PATH = "$env:MINGW_BIN;$env:QT6_MINGW_ROOT\bin;" + $env:PATH
.\build-release\tests\release\tst_core.exe
```

---

## Параметры командной строки

| Параметр | Описание |
| --- | --- |
| `--data-dir <directory>` | Задаёт каталог конфигурации, состояния и встроенной библиотеки ярлыков. |
| `--lang <code>` | Временно переопределяет язык интерфейса (`auto`, `en`, `zh_CN`, `zh_TW`, `ar`, `fr`, `ru`, `es`). |
| `--smoke` | Режим дымовой проверки: инициализирует интерфейс и завершает работу. |
| `--screenshot <file>` | Сохраняет PNG-снимок главного окна и завершает работу. |

---

## Лицензия

Проект распространяется под лицензией [MIT](../LICENSE).
