# ساهم في تطوير سطر

للتبليغ عن مشكلة، افتح [بلاغًا على GitHub](https://github.com/Nourpo/Satr/issues/new). اذكر إصدار سطر وويندوز، وصيغة الفيديو والترجمة، وخطوات تكرار المشكلة والنتيجة المتوقعة. لو أمكن، أرفق مثالًا صغيرًا من صنعك، واحذف أي أسماء أو مسارات شخصية.

## ابدأ بنسختك

اعمل [Fork](https://github.com/Nourpo/Satr/fork) على حسابك، ثم افتح PowerShell 7 على ويندوز 64 بت. استبدل `YOUR-USERNAME` باسم حسابك واختر اسم فرع يصف التعديل.

```powershell
git clone https://github.com/YOUR-USERNAME/Satr.git
Set-Location .\Satr
git switch -c fix/subtitle-timing
```

## أين تعدّل الكود؟

| المهمة | الملفات |
| --- | --- |
| تشغيل التطبيق ومعالجة تفاعل المستخدم | [main.blood](satr/main.blood) و[control.blood](satr/control.blood) |
| تخطيط النافذة والرسم | [screen.blood](satr/screen.blood) |
| قراءة بيانات الفيلم ومطابقة أسماء الملفات | [model.blood](satr/model.blood) |
| تحليل الترجمة وضبط التوقيت والاختبارات | [cue.blood](satr/cue.blood) |
| المعاينة والتصدير عبر FFmpeg | [media.blood](satr/media.blood) |
| الربط مع ويندوز واختيار الملفات وتحويل النصوص | [native.blood](satr/native.blood) و[platform.cpp](satr/platform.cpp) و[win.cpp](satr/win.cpp) |
| معالج تثبيت ويندوز | [Satr.iss](installer/Satr.iss) و[build-setup.ps1](installer/build-setup.ps1) |

## البناء والاختبار

استخدم [Blood 0.0.26](https://github.com/anomalyco/blood/releases/tag/v0.0.26) و[LLVM-MinGW 20261215](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215) بنسخة UCRT x86_64. أضف مجلد `bin` لكل أداة إلى `PATH` في جلسة التطوير. شغّل الأوامر من جذر المشروع.

```powershell
Get-Command blood, clang-23.exe, clang++.exe, windres.exe
Push-Location .\satr
try {
    blood check
    blood test --engine vm
    blood lint
    .\build.ps1
} finally { Pop-Location }
```

لتجربة التطبيق، وفّر `ffmpeg.exe` و`ffprobe.exe` في `PATH` أو انسخهما إلى مجلد `satr\tools`. إذا استخدمت المجلد، نفّذ الأمر التالي حتى يعثر سكربت التحقق عليهما في جلسة PowerShell الحالية.

```powershell
$env:Path = "$PWD\satr\tools;$env:Path"
```

افتح `satr\Satr-Blood.exe` وجرّب الحرق بالإعدادات الافتراضية. استخدم `qa\sample.mp4` مع ملف SRT المطابق. ولتجربة الترجمة المدمجة، افتح `qa\embedded.mkv` واختر مسار الترجمة الثاني بصيغة ASS. تحقّق من النتيجتين بالأوامر التالية. إذا أضاف سطر رقمًا لاسم الملف، استخدم اسم النسخة الجديدة.

```powershell
.\qa\validate.ps1 -Result '.\qa\sample - مترجم.mp4' -Placement Bottom
.\qa\validate.ps1 -Result '.\qa\embedded - مترجم.mp4' -Placement Top
```

يفحص السكربت توقيت ظهور الترجمة ومكانها في الصورة وسلامة مساري الصوت. إذا عدّلت معالج التثبيت، اتبع [خطوات بناء ملف التثبيت](README.md#build-the-offline-installer).

## إرسال تعديل

راجع التغييرات باستخدام `git diff` وأضف الملفات التي عدّلتها فقط. المثال التالي لتعديل توقيت الترجمة.

```powershell
git add -- satr/cue.blood
git commit -m "Fix subtitle timing near the start of a film"
git push -u origin HEAD
```

افتح [طلب دمج](https://github.com/Nourpo/Satr/compare) من فرعك إلى `Nourpo/Satr:main`. وضّح المشكلة وطريقة اختبار الحل، وأضف لقطة شاشة إذا تغيّرت الواجهة. يمكن كتابة وصف الطلب بالعربية أو الإنجليزية.

تُقدّم المساهمات في سطر بموجب [GPL-3.0-only](LICENSE). احتفظ بإشعارات الحقوق والتراخيص عند استخدام مكوّنات خارجية.
