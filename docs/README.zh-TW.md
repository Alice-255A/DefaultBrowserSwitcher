<p align="center">
  <a href="../README.md">English</a> |
  <a href="README.zh-CN.md">简体中文</a> |
  <strong>繁體中文</strong> |
  <a href="README.ar.md">العربية</a> |
  <a href="README.fr.md">Français</a> |
  <a href="README.ru.md">Русский</a> |
  <a href="README.es.md">Español</a>
</p>

# 預設瀏覽器捷徑切換器（Default Browser Switcher）

![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0078D6?style=flat-square)
![Framework](https://img.shields.io/badge/UI-Qt%206%20(C%2B%2B17)-41CD52?style=flat-square)
![Languages](https://img.shields.io/badge/Languages-7%20(incl.%20RTL)-2563EB?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-0F172A?style=flat-square)

一款使用 C++17 與 Qt 6 開發的輕量級 Windows 原生桌面工具，可透過內建瀏覽器捷徑（`.lnk`）一鍵切換 Windows 預設 HTTP/HTTPS 開啟瀏覽器——完整支援 Chromium 多開設定檔（`--user-data-dir` / `--profile-directory`）、Firefox 多設定檔（`-P` / `-profile`）以及各式桌面瀏覽器，**無需系統管理員權限**，亦**不修改 Windows `UserChoice` 雜湊**。

<p align="center">
  <img src="images/preview-en.png" alt="預設瀏覽器捷徑切換器介面預覽" width="880">
</p>

---

## 核心特色

- **內建捷徑庫**：匯入或新建的 `.lnk` 皆由程式內建目錄（`shortcuts/`）獨立管理，不影響桌面原有檔案。
- **分類群組與備註**：支援建立、排序、編輯與刪除多個群組，並提供群組備註與捷徑個別備註；無備註時自動隱藏。
- **自訂顯示名稱與原地重新命名**：顯示名稱與底層 `.lnk` 檔名分離；雙擊清單或右側詳情標題即可就地重新命名，點擊空白處或按 Enter 立即儲存。
- **程式內手動建立捷徑**：自動偵測本機已安裝的桌面瀏覽器、支援 `--user-data-dir` / `-profile` 雙向同步、自訂圖示與即時 HKCU 登錄檔命令預覽。
- **免管理員 HKCU 安全覆寫（相容 Windows 11 24H2）**：僅修改目前使用者 `HKCU\Software\Classes\<ProgId>\shell\open\command`，完整備份原始機碼，隨時一鍵**還原系統預設**。
- **安全防護檢查**：自動偵測 Store AppX 協定、`DelegateExecute` 攔截、外部未託管覆寫與狀態遭異動。
- **系統匣快速切換**：可設定關閉時最小化至系統匣，透過分組右鍵選單快速切換預設瀏覽器或還原系統預設。
- **7 種介面語言（含阿拉伯文 RTL）**：支援英文、簡體中文、繁體中文、阿拉伯文（完整右至左鏡像）、法文、俄文與西班牙文；預設跟隨系統語言，不支援時自動回退英文，底部狀態列可即時熱切換。

---

## 快速開始（可攜發行版）

1. 前往 [GitHub Releases](https://github.com/Alice-255A/DefaultBrowserSwitcher/releases) 下載 `DefaultBrowserSwitcher-v1.1.0-win64-portable.zip`。
2. 視需要依 `SHA256SUMS.txt` 驗證雜湊值後解壓縮至任意資料夾。
3. 執行 `DefaultBrowserSwitcher.exe`。
4. 點擊 **+ 新增捷徑** 或 **匯入捷徑**（或直接將 `.lnk` 拖曳至視窗），選擇項目後點擊 **設為預設瀏覽器**。
5. 隨時點擊 **還原系統預設** 即可依備份完整復原 HKCU 設定。

---

## 運作原理

1. 讀取系統目前的 `http` 與 `https` 預設 `ProgId`（如 `ChromeHTML`、`MSEdgeHTM`、`FirefoxURL-...`）。
2. 驗證目前處理常式為一般桌面瀏覽器（非 AppX 協定且未被 `DelegateExecute` 接管）。
3. 備份既有的 `HKCU\Software\Classes\<ProgId>\shell\open\command` 狀態至 `chrome-default.state.json`。
4. 依瀏覽器引擎寫入對應關聯命令：
   - **Chromium 核心**：`"<exe>" <args> --single-argument %1`
   - **Firefox / Gecko**：`"<exe>" <args> -url "%1"`
   - **一般桌面瀏覽器**：`"<exe>" <args> "%1"`
5. 呼叫 `SHChangeNotify(SHCNE_ASSOCCHANGED, ...)` 使變更立即生效。

---

## 從原始碼建置

### 環境需求

- Windows 10/11（64 位元）
- **Qt 6.8+** 與 **MinGW 64-bit** 工具鏈（`qmake`、`lrelease`、`windeployqt`、`mingw32-make`）

### 編譯、部署與封裝

```powershell
$env:QT6_MINGW_ROOT = "C:\Qt\6.8.3\mingw_64"
$env:MINGW_BIN      = "C:\Qt\Tools\mingw1310_64\bin"

.\scripts\deploy.ps1 -Version 1.1.0 -CreateZip
```

### 執行單元測試

```powershell
$env:PATH = "$env:MINGW_BIN;$env:QT6_MINGW_ROOT\bin;" + $env:PATH
.\build-release\tests\release\tst_core.exe
```

---

## 命令列參數

| 參數 | 說明 |
| --- | --- |
| `--data-dir <directory>` | 指定設定檔、狀態檔與內建捷徑庫目錄。 |
| `--lang <code>` | 暫時覆寫啟動介面語言（`auto`、`en`、`zh_CN`、`zh_TW`、`ar`、`fr`、`ru`、`es`）。 |
| `--smoke` | 冒煙測試模式：完成介面初始化後自動結束。 |
| `--screenshot <file>` | 擷取主視窗 PNG 截圖後自動結束。 |

---

## 授權條款

本專案採用 [MIT License](../LICENSE) 授權。
