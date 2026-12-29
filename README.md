# سَطْر | Satr

برنامج لويندوز يحرق الترجمة على صورة الفيلم ويحفظ نسخة MP4 جديدة. تظل الترجمة ظاهرة حتى على المشغّلات التي لا تدعم ملفات الترجمة، ويظل الفيلم الأصلي كما هو.

**[تحميل سطر لويندوز 10 و11 ‏(64 بت) — Satr-Setup.exe](https://github.com/Nourpo/Satr/releases/latest/download/Satr-Setup.exe)** · [كل الإصدارات](https://github.com/Nourpo/Satr/releases) · [دليل الاستخدام](docs/guide-ar.txt)

ملف تثبيت واحد بحجم 35 ميجابايت تقريبًا، يضم FFmpeg وFFprobe. بعد تنزيله يمكنك تثبيت سطر واستخدامه بدون إنترنت أو تنزيلات إضافية.

![واجهة سطر ومعاينة ترجمة عربية على مشهد جبلي](docs/satr.png)

## ابدأ من هنا

1. افتح `Satr-Setup.exe` واضغط **تثبيت** ثم **إنهاء**. ستجد اختصار **Satr** على سطح المكتب وفي قائمة ابدأ.
2. اسحب الفيلم وملف الترجمة إلى النافذة. إذا تطابق الاسمان، يبحث سطر عن الترجمة في مجلد الفيلم تلقائيًا.
3. راجع اللقطة واستخدم السهمين للتنقل بين الجُمل. اضغط على اسم الترجمة لاختيار ملف آخر أو مسار نصي مدمج.
4. اضبط الخط واللون والتوقيت من **الإعدادات** عند الحاجة. اضغط **ابدأ الحرق** لحفظ النسخة الجديدة بجوار الفيلم أو في المجلد الذي اخترته.

تتم المعالجة محليًا. لتحريك النافذة اسحب المساحة الفارغة بالأعلى. يمكنك إزالة سطر من التطبيقات المثبتة في إعدادات ويندوز.

ملف التثبيت غير موقّع رقميًا، فقد يعرض ويندوز تنبيهًا عن الناشر. تتوفّر بصمات الملفات في [صفحة الإصدار](https://github.com/Nourpo/Satr/releases/latest).

## الملفات المدعومة

- يدعم سطر ملفات SRT وVTT وASS وSSA ويقرأ النصوص العربية القديمة بترميز Windows-1256.
- يمكن استخدام مسارات نصية مدمجة مثل SubRip وASS وmov_text. لا يدعم المسارات المصوّرة مثل PGS وVobSub.
- المعاينة لقطات ثابتة. يخرج الفيديو بصيغة H.264 داخل MP4 بألوان SDR. تُنسخ مسارات AAC وتُحوّل بقية مسارات الصوت إلى AAC.

## Build on Windows x64

The application logic, layout, subtitle timing and FFmpeg pipeline are written in Blood. The C++ bridge provides Win32 window management, GDI+ drawing, native dialogs and text conversion.

Use PowerShell 7 with [Blood 0.0.26](https://github.com/anomalyco/blood/releases/tag/v0.0.26) and [LLVM-MinGW 20261215](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215) on `PATH`. The build uses the x64 UCRT toolchain with `clang-23.exe`, `clang++.exe` and `windres.exe`.

```powershell
Set-Location satr
blood check
blood test --engine vm
blood lint
.\build.ps1
```

The build produces `satr/Satr-Blood.exe`. The [standalone executable](https://github.com/Nourpo/Satr/releases/latest/download/Satr-Blood.exe) expects `ffmpeg.exe` and `ffprobe.exe` in a sibling `tools` directory, or on `PATH` if that directory is absent. FFmpeg needs libass, libx264 and AAC support. The installer includes both tools and leaves the system `PATH` unchanged.

### Build the offline installer

Use [Inno Setup](https://jrsoftware.org/isinfo.php) with the Arabic language file (tested with 6.4.3). Extract [FFmpeg 9.0.2 Essentials](https://github.com/GyanD/codexffmpeg/releases/download/9.0.2/ffmpeg-9.0.2-essentials_build.7z) under `installer/.deps`. The [FFmpeg notice](installer/FFmpeg-notice.txt) lists the archive checksum, license and corresponding source. Run from the repository root with `ISCC.exe` on `PATH` or pass its full path using `-Compiler`.

```powershell
.\installer\build-setup.ps1 -MediaDir '.\installer\.deps\ffmpeg-9.0.2-essentials_build'
```

The script checks the SHA-256 hashes of the bundled FFmpeg files and writes `installer/out/Satr-Setup.exe`.

### Check an export

Open `qa/sample.mp4` with its matching subtitle, keep the default settings and run this command from the repository root with both media tools on `PATH`.

```powershell
.\qa\validate.ps1 -Result '.\qa\sample - مترجم.mp4' -Placement Bottom
```

The validation script checks duration, burned subtitle pixels, timing and both audio tracks. See [third-party notices](licenses/) for the build components.
