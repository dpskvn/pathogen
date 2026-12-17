; SPDX-License-Identifier: MIT
; Inno Setup script for the Windows installer: VST3 plug-in and standalone app.
; Built by the CI (see .github/workflows/build.yml) with
;   ISCC /DVersion=<x.y.z> /DArtefacts=<JUCE artefacts dir> /O<output dir> scripts\installer-windows.iss

[Setup]
AppId={{5AB9EF3D-90D4-438A-A2F3-27EE2D59337A}
AppName=Pathogen
AppVersion={#Version}
AppVerName=Pathogen {#Version}
AppPublisher=Dino Paskvan
AppPublisherURL=https://github.com/dpskvn/pathogen
DefaultDirName={autopf}\Pathogen
DisableProgramGroupPage=yes
LicenseFile=..\plugin\LICENSE
OutputBaseFilename=Pathogen-{#Version}-Windows-Setup
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
MinVersion=10.0
Compression=lzma2
SolidCompression=yes
UninstallDisplayName=Pathogen {#Version}
SetupIconFile=..\plugin\icons\Pathogen.ico
; The icon file itself, so Apps & features shows it even without the standalone app.
UninstallDisplayIcon={app}\Pathogen.ico
WizardStyle=modern

[Types]
Name: "full"; Description: "VST3 plug-in and standalone app"
Name: "custom"; Description: "Choose"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (Common Files\VST3)"; Types: full custom
Name: "app"; Description: "Standalone app"; Types: full custom

[Files]
Source: "{#Artefacts}\VST3\Pathogen.vst3\*"; DestDir: "{commoncf64}\VST3\Pathogen.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\Pathogen.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\plugin\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\plugin\icons\Pathogen.ico"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Pathogen"; Filename: "{app}\Pathogen.exe"; Components: app
