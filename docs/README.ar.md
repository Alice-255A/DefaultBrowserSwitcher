<p align="center">
  <a href="../README.md">English</a> |
  <a href="README.zh-CN.md">简体中文</a> |
  <a href="README.zh-TW.md">繁體中文</a> |
  <strong>العربية</strong> |
  <a href="README.fr.md">Français</a> |
  <a href="README.ru.md">Русский</a> |
  <a href="README.es.md">Español</a>
</p>

<div dir="rtl">

# مبدّل المتصفح الافتراضي عبر الاختصارات (Default Browser Switcher)

<p align="center">
  <img src="https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0078D6?style=flat-square" alt="Platform">
  <img src="https://img.shields.io/badge/UI-Qt%206%20(C%2B%2B17)-41CD52?style=flat-square" alt="UI">
  <img src="https://img.shields.io/badge/Languages-7%20(incl.%20RTL)-2563EB?style=flat-square" alt="Languages">
  <img src="https://img.shields.io/badge/License-MIT-0F172A?style=flat-square" alt="License">
</p>

تطبيق سطح مكتب خفيف وأصلي لنظام Windows مبني بلغة C++17 وإطار Qt 6، يتيح لك تبديل المتصفح الافتراضي لروابط HTTP وHTTPS باستخدام اختصارات المتصفح المُدارة (`.lnk`) — بما في ذلك ملفات تعريف Chromium المتعددة (`--user-data-dir` / `--profile-directory`) وملفات Firefox (`-P` / `-profile`) وأي متصفح سطح مكتب آخر — **دون الحاجة إلى صلاحيات المسؤول** و**دون تعديل تجزئة `UserChoice` في Windows**.

<p align="center">
  <img src="images/preview-ar-rtl.png" alt="معاينة واجهة مبدّل المتصفح الافتراضي باللغة العربية (RTL)" width="880">
</p>

---

## أبرز الميزات

- **مكتبة اختصارات مدمجة**: يحفظ التطبيق جميع اختصارات `.lnk` المستوردة أو المُنشأة في مجلد مدمج (`shortcuts/`) بشكل مستقل عن ملفات سطح المكتب.
- **مجموعات وملاحظات منظمة**: صنّف الاختصارات داخل مجموعات مخصصة مع ملاحظات لكل مجموعة ولكل اختصار، مع إخفاء الملاحظات تلقائياً عندما تكون فارغة.
- **أسماء عرض مخصصة وإعادة تسمية فورية**: افصل اسم العرض عن اسم ملف `.lnk`؛ انقر نقراً مزدوجاً على الاسم لإعادة التسمية مباشرة في نفس المكان.
- **إنشاء اختصارات داخل التطبيق**: اكتشف المتصفحات المثبتة تلقائياً، وقم بمزامنة وسائط `--user-data-dir` و`-profile` في الاتجاهين، واختر أيقونة مخصصة مع معاينة فورية لأمر السجل HKCU.
- **تجاوز آمن عبر HKCU فقط (متوافق مع Windows 11 24H2)**: يعدّل المفتاح `HKCU\Software\Classes\<ProgId>\shell\open\command` فقط مع نسخ احتياطي كامل للحالة السابقة واستعادة الافتراضي بنقرة واحدة.
- **فحوصات أمان متقدمة**: يكتشف بروتوكولات AppX ومعالجات `DelegateExecute` والتعديلات الخارجية غير المُدارة قبل تطبيق أي تغيير.
- **تبديل سريع من شريط النظام**: خيار التصغير إلى شريط النظام مع قائمة منبثقة مصنفة حسب المجموعات.
- **دعم 7 لغات مع تخطيط RTL كامل**: العربية (مع انعكاس كامل للواجهة من اليمين إلى اليسار وعزل المسارات والأوامر بنظام BiDi)، الإنجليزية، الصينية المبسطة، الصينية التقليدية، الفرنسية، الروسية، والإسبانية. يتبع لغة النظام تلقائياً ويعود إلى الإنجليزية عند عدم توفر اللغة، مع تبديل فوري من شريط الحالة دون إعادة تشغيل.

---

## البدء السريع (النسخة المحمولة)

1. نزّل الملف `DefaultBrowserSwitcher-v1.1.0-win64-portable.zip` من صفحة [إصدارات GitHub](https://github.com/Alice-255A/DefaultBrowserSwitcher/releases).
2. تحقّق اختيارياً من بصمة الملف عبر `SHA256SUMS.txt` ثم فك الضغط في أي مجلد.
3. شغّل `DefaultBrowserSwitcher.exe`.
4. انقر على **+ اختصار جديد** أو **استيراد اختصار** (أو اسحب ملفات `.lnk` وأفلتها داخل النافذة)، ثم اختر **تعيين كمتصفح افتراضي**.
5. يمكنك النقر على **استعادة الافتراضي** في أي وقت لإلغاء التجاوز والعودة إلى إعدادات النظام الأصلية بأمان.

---

## آلية العمل

1. يقرأ التطبيق معرّفات `ProgId` الافتراضية الحالية لبروتوكولَي `http` و`https` (مثل `ChromeHTML` و`MSEdgeHTM` و`FirefoxURL-...`).
2. يتحقق من أن المعالج الحالي هو متصفح سطح مكتب تقليدي وليس بروتوكول AppX أو محجوباً عبر `DelegateExecute`.
3. ينسخ الحالة السابقة للمفتاح `HKCU\Software\Classes\<ProgId>\shell\open\command` احتياطياً في الملف `chrome-default.state.json`.
4. يكتب أمر التشغيل المناسب حسب نواة المتصفح:
   - **متصفحات Chromium**: `"<exe>" <args> --single-argument %1`
   - **متصفحات Firefox / Gecko**: `"<exe>" <args> -url "%1"`
   - **المتصفحات العامة**: `"<exe>" <args> "%1"`
5. يستدعي `SHChangeNotify(SHCNE_ASSOCCHANGED, ...)` لتفعيل التغيير فوراً.

---

## البناء من الشيفرة المصدرية

### المتطلبات

- نظام Windows 10 أو Windows 11 (بمعمارية 64 بت).
- **Qt 6.8+** مع حزمة **MinGW 64-bit** (`qmake` و`lrelease` و`windeployqt` و`mingw32-make`).

### البناء والتغليف

<div dir="ltr">

```powershell
$env:QT6_MINGW_ROOT = "C:\Qt\6.8.3\mingw_64"
$env:MINGW_BIN      = "C:\Qt\Tools\mingw1310_64\bin"

.\scripts\deploy.ps1 -Version 1.1.0 -CreateZip
```

</div>

### تشغيل الاختبارات الآلية

<div dir="ltr">

```powershell
$env:PATH = "$env:MINGW_BIN;$env:QT6_MINGW_ROOT\bin;" + $env:PATH
.\build-release\tests\release\tst_core.exe
```

</div>

---

## خيارات سطر الأوامر

| الخيار | الوصف |
| --- | --- |
| `--data-dir <directory>` | تحديد مجلد مخصص لملفات الإعداد والحالة ومكتبة الاختصارات. |
| `--lang <code>` | فرض لغة واجهة مؤقتاً (`auto`, `en`, `zh_CN`, `zh_TW`, `ar`, `fr`, `ru`, `es`). |
| `--smoke` | وضع الفحص السريع: تهيئة الواجهة ثم الخروج تلقائياً. |
| `--screenshot <file>` | حفظ لقطة شاشة للنافذة الرئيسية بصيغة PNG ثم الخروج. |

---

## الترخيص

هذا المشروع مرخّص بموجب [رخصة MIT](../LICENSE).

</div>
