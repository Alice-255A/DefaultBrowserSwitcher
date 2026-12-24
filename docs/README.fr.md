<p align="center">
  <a href="../README.md">English</a> |
  <a href="README.zh-CN.md">简体中文</a> |
  <a href="README.zh-TW.md">繁體中文</a> |
  <a href="README.ar.md">العربية</a> |
  <strong>Français</strong> |
  <a href="README.ru.md">Русский</a> |
  <a href="README.es.md">Español</a>
</p>

# Default Browser Switcher

![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0078D6?style=flat-square)
![Framework](https://img.shields.io/badge/UI-Qt%206%20(C%2B%2B17)-41CD52?style=flat-square)
![Languages](https://img.shields.io/badge/Languages-7%20(incl.%20RTL)-2563EB?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-0F172A?style=flat-square)

Application de bureau Windows native développée en C++17 et Qt 6 permettant de changer le navigateur HTTP/HTTPS par défaut à l'aide de raccourcis gérés (`.lnk`) — y compris les profils multiples Chromium (`--user-data-dir` / `--profile-directory`), Firefox (`-P` / `-profile`) ou tout navigateur classique — **sans droits administrateur** et **sans altérer les hachages `UserChoice` de Windows**.

<p align="center">
  <img src="images/preview-en.png" alt="Aperçu de Default Browser Switcher" width="880">
</p>

---

## Fonctionnalités principales

- **Bibliothèque intégrée de raccourcis** : Gère les fichiers `.lnk` importés ou créés dans un dossier interne (`shortcuts/`), indépendamment du Bureau.
- **Groupes et remarques** : Organisez vos raccourcis par catégories avec notes optionnelles par groupe et par profil (masquées automatiquement lorsqu'elles sont vides).
- **Noms personnalisés et renommage en ligne** : Dissociez le nom affiché du nom de fichier `.lnk` et double-cliquez simplement sur un nom pour le renommer sur place.
- **Créateur de raccourcis intégré** : Détection automatique des navigateurs installés, synchronisation bidirectionnelle de `--user-data-dir` / `-profile`, choix d'icône et aperçu en direct de la commande HKCU.
- **Redirection HKCU sans droits administrateur (compatible Windows 11 24H2)** : Écrit uniquement dans `HKCU\Software\Classes\<ProgId>\shell\open\command` avec sauvegarde complète et restauration en un clic.
- **Contrôles de sécurité** : Détecte les gestionnaires Store AppX, les clés `DelegateExecute`, les remplacements externes non gérés et les modifications externes de l'état.
- **Changement rapide depuis la zone de notification** : Réduction optionnelle dans la barre système avec menu groupé.
- **7 langues intégrées (dont l'arabe RTL)** : Anglais, chinois simplifié, chinois traditionnel, arabe (interface complète droite à gauche), français, russe et espagnol, avec détection de la langue système, repli vers l'anglais et changement instantané sans redémarrage.

---

## Démarrage rapide (version portable)

1. Téléchargez `DefaultBrowserSwitcher-v1.1.0-win64-portable.zip` depuis la page [GitHub Releases](https://github.com/Alice-255A/DefaultBrowserSwitcher/releases).
2. Vérifiez si souhaité l'empreinte SHA-256 via `SHA256SUMS.txt`, puis extrayez l'archive.
3. Lancez `DefaultBrowserSwitcher.exe`.
4. Cliquez sur **+ Nouveau raccourci** ou **Importer un raccourci** (ou glissez-déposez des fichiers `.lnk`), puis cliquez sur **Définir par défaut**.
5. Cliquez sur **Rétablir par défaut** à tout moment pour annuler proprement la redirection HKCU.

---

## Fonctionnement

1. Lit les `ProgId` actifs pour `http` et `https` (par ex. `ChromeHTML`, `MSEdgeHTM`, `FirefoxURL-...`).
2. Vérifie que le gestionnaire actif est un navigateur de bureau standard (ni AppX ni bloqué par `DelegateExecute`).
3. Sauvegarde l'état existant de `HKCU\Software\Classes\<ProgId>\shell\open\command` dans `chrome-default.state.json`.
4. Génère et applique la commande adaptée au moteur :
   - **Chromium** : `"<exe>" <args> --single-argument %1`
   - **Firefox / Gecko** : `"<exe>" <args> -url "%1"`
   - **Autres navigateurs** : `"<exe>" <args> "%1"`
5. Notifie Windows via `SHChangeNotify(SHCNE_ASSOCCHANGED, ...)` pour une prise en compte immédiate.

---

## Compilation depuis les sources

### Prérequis

- Windows 10/11 (x64)
- **Qt 6.8+** avec la chaîne d'outils **MinGW 64 bits** (`qmake`, `lrelease`, `windeployqt`, `mingw32-make`)

### Compilation et empaquetage

```powershell
$env:QT6_MINGW_ROOT = "C:\Qt\6.8.3\mingw_64"
$env:MINGW_BIN      = "C:\Qt\Tools\mingw1310_64\bin"

.\scripts\deploy.ps1 -Version 1.1.0 -CreateZip
```

### Exécution des tests unitaires

```powershell
$env:PATH = "$env:MINGW_BIN;$env:QT6_MINGW_ROOT\bin;" + $env:PATH
.\build-release\tests\release\tst_core.exe
```

---

## Options en ligne de commande

| Option | Description |
| --- | --- |
| `--data-dir <directory>` | Définit le dossier de configuration, d'état et de bibliothèque `.lnk`. |
| `--lang <code>` | Remplace temporairement la langue (`auto`, `en`, `zh_CN`, `zh_TW`, `ar`, `fr`, `ru`, `es`). |
| `--smoke` | Mode test rapide : initialise l'interface puis quitte automatiquement. |
| `--screenshot <file>` | Enregistre une capture PNG de la fenêtre principale puis quitte. |

---

## Licence

Ce projet est distribué sous licence [MIT](../LICENSE).
