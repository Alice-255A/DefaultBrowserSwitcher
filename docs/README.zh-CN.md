<p align="center">
  <a href="../README.md">English</a> |
  <strong>简体中文</strong> |
  <a href="README.zh-TW.md">繁體中文</a> |
  <a href="README.ar.md">العربية</a> |
  <a href="README.fr.md">Français</a> |
  <a href="README.ru.md">Русский</a> |
  <a href="README.es.md">Español</a>
</p>

# 默认浏览器快捷方式切换器（Default Browser Switcher）

![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0078D6?style=flat-square)
![Framework](https://img.shields.io/badge/UI-Qt%206%20(C%2B%2B17)-41CD52?style=flat-square)
![Languages](https://img.shields.io/badge/Languages-7%20(incl.%20RTL)-2563EB?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-0F172A?style=flat-square)

一款基于 C++17 与 Qt 6 编写的轻量级 Windows 原生桌面工具，可通过内置浏览器快捷方式（`.lnk`）一键切换 Windows 默认 HTTP/HTTPS 打开浏览器——全面支持 Chromium 多开实例（`--user-data-dir` / `--profile-directory`）、Firefox 多配置（`-P` / `-profile`）以及各类桌面浏览器，**无需管理员权限**，**不篡改 Windows `UserChoice` 哈希**。

<p align="center">
  <img src="images/preview-zh-CN.png" alt="默认浏览器快捷方式切换器界面预览（简体中文）" width="880">
</p>

---

## 核心特性

- **内置快捷方式库**：导入或新建的 `.lnk` 均由程序内置目录（`shortcuts/`）独立托管，与桌面文件互不影响。
- **多分组管理与备注**：支持创建、排序、编辑和删除多个分类分组，支持分组备注与快捷方式单独备注；无备注时自动隐藏备注区域，界面清爽无冗余。
- **自定义显示名称与原地重命名**：显示名称与底层 `.lnk` 文件名解耦；双击列表卡片或右侧详情页标题即可就地丝滑重命名，点击空白处或按回车立即保存。
- **应用内手动创建快捷方式**：支持自动扫描本机已安装的桌面浏览器、可视化选择多开数据目录并与 `--user-data-dir` / `-profile` 参数双向同步、自定义图标以及实时预览将写入注册表的完整命令。
- **免管理员 HKCU 安全重定向（适配 Windows 11 24H2）**：仅修改当前用户 `HKCU\Software\Classes\<ProgId>\shell\open\command`，完整备份原有键值，随时一键**还原系统默认**。
- **安全与异常检测**：自动识别 Store AppX 协议、拦截型 `DelegateExecute`、外部未托管覆写及状态篡改，避免误操作。
- **系统托盘快速切换**：可选关闭时最小化到托盘，右键托盘菜单按分组一键切换默认浏览器或恢复系统默认。
- **7 种界面语言（含阿拉伯文 RTL）**：内置英文、简体中文、繁体中文、阿拉伯文（完整右向左镜像布局）、法文、俄文、西班牙文；默认跟随系统主语言，不支持时自动回退为英文，并支持在底部状态栏实时切换免重启。

---

## 快速上手（便携发布版）

1. 前往 [GitHub Releases](https://github.com/Alice-255A/DefaultBrowserSwitcher/releases) 下载 `DefaultBrowserSwitcher-v1.1.0-win64-portable.zip`。
2. （可选）使用 `SHA256SUMS.txt` 校验压缩包完整性，解压至任意目录。
3. 双击运行 `DefaultBrowserSwitcher.exe`。
4. 点击 **+ 新建快捷方式** 或 **导入快捷方式**（也可直接将 `.lnk` 拖拽入主窗口），选中目标实例后点击 **设为默认打开浏览器**（或双击卡片非标题区域）。
5. 如需恢复，随时点击顶部 **还原系统默认** 即可按备份干净撤销全部 HKCU 覆写。

---

## 工作原理

Windows 10/11 对 `UserChoice` / `UserChoiceLatest` 采用了哈希校验保护。本程序不破坏 `UserChoice`，而是采用安全的当前用户级命令覆写方案：

1. 读取系统当前 `http` 与 `https` 协议对应的默认 `ProgId`（例如 `ChromeHTML`、`MSEdgeHTM`、`FirefoxURL-...`）。
2. 校验当前处理器为传统桌面浏览器（非 AppX 应用协议且无 `DelegateExecute` 劫持）。
3. 将原有 `HKCU\Software\Classes\<ProgId>\shell\open\command` 状态与新建父键记录备份至 `chrome-default.state.json`。
4. 按浏览器内核生成规范关联命令并写入 HKCU：
   - **Chromium 内核**（Chrome、Edge、Brave、Vivaldi、Opera 等）：`"<exe>" <args> --single-argument %1`
   - **Firefox / Gecko**：`"<exe>" <args> -url "%1"`
   - **通用桌面浏览器**：`"<exe>" <args> "%1"`
5. 调用 `SHChangeNotify(SHCNE_ASSOCCHANGED, ...)` 通知 Windows 立即生效。

> **说明**：由于 `ChromeHTML` 等 ProgId 同时关联 `http`、`https` 以及本地 `.html` 文件，重定向生效期间打开这些入口也会使用所选浏览器实例；点击**还原系统默认**即可完整复原。

---

## 从源码构建

### 环境要求

- Windows 10/11（64 位）
- **Qt 6.8+** 与 **MinGW 64-bit** 工具链（包含 `qmake`、`lrelease`、`windeployqt`、`mingw32-make`、GCC 13+）

### 编译翻译、构建与打包

```powershell
# 指定本机 Qt6 MinGW 与编译器路径（或将两者 bin 目录加入 PATH）
$env:QT6_MINGW_ROOT = "C:\Qt\6.8.3\mingw_64"
$env:MINGW_BIN      = "C:\Qt\Tools\mingw1310_64\bin"

# 执行全量 Release 构建、依赖部署至 dist/ 并生成便携 ZIP 包
.\scripts\deploy.ps1 -Version 1.1.0 -CreateZip
```

### 运行单元测试

```powershell
$env:PATH = "$env:MINGW_BIN;$env:QT6_MINGW_ROOT\bin;" + $env:PATH
.\build-release\tests\release\tst_core.exe
```

---

## 命令行参数

| 参数 | 说明 |
| --- | --- |
| `--data-dir <directory>` | 指定配置、状态与内置快捷方式目录。 |
| `--lang <code>` | 临时指定启动语言（`auto`、`en`、`zh_CN`、`zh_TW`、`ar`、`fr`、`ru`、`es`）。 |
| `--smoke` | 冒烟测试模式：完成界面初始化后自动退出。 |
| `--screenshot <file>` | 渲染主窗口并导出 PNG 截图后自动退出。 |

---

## 开源协议

本项目采用 [MIT License](../LICENSE) 开源。
