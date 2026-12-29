# سَطْر | Satr

برنامج لويندوز يحرق الترجمة على صورة الفيلم ويحفظ نسخة MP4 جديدة. تظل الترجمة ظاهرة حتى على المشغّلات التي لا تدعم ملفات الترجمة، ويظل الفيلم الأصلي كما هو.

[تحميل Satr لويندوز 64 بت](https://github.com/Nourpo/Satr/releases/latest/download/Satr-Blood.exe) · [كل الإصدارات](https://github.com/Nourpo/Satr/releases) · [دليل الاستخدام](docs/guide-ar.txt)

![واجهة سطر ومعاينة ترجمة عربية على مشهد جبلي](docs/satr.png)

## ابدأ من هنا

1. تأكد من أن الأمرين `ffmpeg` و`ffprobe` متاحان في `PATH`. يحتاج البرنامج إلى FFmpeg يدعم `libass` و`libx264` و`AAC`.
2. شغّل `Satr-Blood.exe` واسحب الفيلم وملف الترجمة إلى النافذة. إذا تطابق الاسمان، يبحث سطر عن الترجمة في مجلد الفيلم تلقائيًا.
3. راجع اللقطة واستخدم السهمين للتنقل بين الجُمل. اضغط على اسم الترجمة لاختيار ملف آخر أو مسار نصي مدمج.
4. اضبط الخط واللون والتوقيت من **الإعدادات** عند الحاجة. اضغط **ابدأ الحرق** لحفظ النسخة الجديدة بجوار الفيلم أو في المجلد الذي اخترته.

تتم المعالجة محليًا. لا حاجة إلى تثبيت مترجم Blood لتشغيل البرنامج. لتحريك النافذة اسحب المساحة الفارغة بالأعلى.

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

The executable is written to `satr/Satr-Blood.exe`. To check an export, open `qa/sample.mp4` with its matching subtitle, keep the default settings and run this command from the repository root.

```powershell
.\qa\validate.ps1 -Result '.\qa\sample - مترجم.mp4' -Placement Bottom
```

The validation script checks duration, burned subtitle pixels, timing and both audio tracks. See [third-party notices](licenses/) for the build components.
