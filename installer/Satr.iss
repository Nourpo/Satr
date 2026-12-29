; Copyright (C) 2026 Nourpo
; SPDX-License-Identifier: GPL-3.0-only

#define Version "2.2.0"
#ifndef MediaDir
  #error Supply the verified FFmpeg Essentials directory with /DMediaDir=...
#endif

[Setup]
AppId={{2D8DA46A-5635-4749-8CF5-8369B9D582AD}
AppName=Satr
AppVerName=Satr {#Version}
AppVersion={#Version}
AppPublisher=Nourpo
AppPublisherURL=https://github.com/Nourpo/Satr
AppSupportURL=https://github.com/Nourpo/Satr/issues
AppUpdatesURL=https://github.com/Nourpo/Satr/releases
VersionInfoVersion={#Version}.0
VersionInfoDescription=Satr Offline Setup - Windows x64
VersionInfoProductName=Satr
VersionInfoCompany=Nourpo
DefaultDirName={localappdata}\Programs\Satr
DefaultGroupName=Satr
DisableProgramGroupPage=yes
DisableWelcomePage=no
DisableReadyPage=yes
DisableDirPage=yes
AllowNoIcons=yes
UsePreviousGroup=no
UsePreviousTasks=no
PrivilegesRequired=lowest
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=out
OutputBaseFilename=Satr-Setup
SetupIconFile=..\satr\satr.ico
UninstallDisplayName=Satr {#Version}
UninstallDisplayIcon={app}\Satr-Blood.exe
UninstallFilesDir={app}\uninstall
Compression=lzma/max
SolidCompression=yes
LZMADictionarySize=131072
LZMAUseSeparateProcess=yes
WizardStyle=modern
WizardImageFile=art\hero.bmp
WizardSmallImageFile=art\small.bmp
WizardImageStretch=yes
ShowLanguageDialog=no
CloseApplications=yes
CloseApplicationsFilter=Satr-Blood.exe
RestartApplications=no
SetupLogging=no

[Languages]
Name: "arabic"; MessagesFile: "compiler:Languages\Arabic.isl"

[Messages]
arabic.WelcomeLabel1=تثبيت سطر
arabic.WelcomeLabel2=سيثبّت هذا المعالج برنامج سطر وأدوات حرق الترجمة على حسابك في ويندوز.%n%nكل ما تحتاجه موجود في هذا الملف. يمكنك التثبيت بدون إنترنت.%n%nستجد اختصار سطر على سطح المكتب وفي قائمة ابدأ.
arabic.ButtonNext=تثبيت
arabic.ButtonInstall=تثبيت
arabic.WizardInstalling=جارٍ تثبيت سطر
arabic.FinishedHeadingLabel=سطر جاهز للاستخدام
arabic.FinishedLabel=افتح سطر واسحب الفيلم وملف الترجمة إلى النافذة. سيحفظ البرنامج نسخة مترجمة بجوار الفيلم الأصلي.
arabic.FinishedLabelNoIcons=اكتمل تثبيت سطر وأدوات الفيديو.
arabic.ClickFinish=اضغط على «إنهاء» لإغلاق معالج التثبيت.

[Files]
Source: "..\satr\Satr-Blood.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}\licenses"; DestName: "Satr-GPLv3.txt"; Flags: ignoreversion
Source: "{#MediaDir}\bin\ffmpeg.exe"; DestDir: "{app}\tools"; Flags: ignoreversion
Source: "{#MediaDir}\bin\ffprobe.exe"; DestDir: "{app}\tools"; Flags: ignoreversion
Source: "{#MediaDir}\LICENSE"; DestDir: "{app}\licenses"; DestName: "FFmpeg-GPLv3.txt"; Flags: ignoreversion
Source: "{#MediaDir}\README.txt"; DestDir: "{app}\licenses"; DestName: "FFmpeg-configuration.txt"; Flags: ignoreversion
Source: "..\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "FFmpeg-notice.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "..\docs\guide-ar.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{userdesktop}\Satr"; Filename: "{app}\Satr-Blood.exe"; WorkingDir: "{app}"; Comment: "سطر — حرق الترجمة على الأفلام"; Check: not WizardNoIcons
Name: "{userprograms}\Satr"; Filename: "{app}\Satr-Blood.exe"; WorkingDir: "{app}"; Comment: "سطر — حرق الترجمة على الأفلام"; Check: not WizardNoIcons

[Run]
Filename: "{app}\Satr-Blood.exe"; WorkingDir: "{app}"; Description: "تشغيل سطر الآن"; Flags: nowait postinstall skipifsilent
