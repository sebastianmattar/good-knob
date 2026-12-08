; The Windows installer (Inno Setup 6): the VST3 and CLAP plug-ins into the shared plug-in
; folders, and the Standalone app into Program Files, each a component the user can leave out.
; Unsigned, so SmartScreen may warn before it runs (README, Installing). Built in CI:
;   iscc /DVersion=x.y.z /DSource=<dir with VST3\ CLAP\ Standalone\> /O<out dir> GoodKnob.iss

#ifndef Version
  #define Version "0.0.0"
#endif
#ifndef Source
  #define Source "..\..\plugin\build\GoodKnob_artefacts\Release"
#endif

[Setup]
; the same AppId in every version, so a new version replaces the old one
AppId={{228A7874-B1F4-4A96-9812-08FE0FCD41DA}
AppName=Good Knob
AppVersion={#Version}
AppVerName=Good Knob {#Version}
AppPublisher=Sebastian Mattar
AppPublisherURL=https://github.com/sebastianmattar/good-knob
AppSupportURL=https://github.com/sebastianmattar/good-knob/issues
DefaultDirName={autopf}\Good Knob
DisableProgramGroupPage=yes
DisableDirPage=yes
LicenseFile=..\..\LICENSE
OutputBaseFilename=Good-Knob-{#Version}-Windows-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=Good Knob
UninstallDisplayIcon={app}\Good Knob.exe

[Types]
Name: "full"; Description: "All formats"
Name: "custom"; Description: "Choose the formats"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (most DAWs)"; Types: full custom
Name: "clap"; Description: "CLAP plug-in (Bitwig Studio, REAPER and other CLAP hosts)"; Types: full custom
Name: "app"; Description: "Standalone app"; Types: full custom

[Files]
Source: "{#Source}\VST3\Good Knob.vst3\*"; DestDir: "{commoncf64}\VST3\Good Knob.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Source}\CLAP\Good Knob.clap"; DestDir: "{commoncf64}\CLAP"; Components: clap; Flags: ignoreversion
Source: "{#Source}\Standalone\Good Knob.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Good Knob"; Filename: "{app}\Good Knob.exe"; Components: app

[Messages]
FinishedLabel=Good Knob is installed. Restart your DAW, or rescan its plug-ins, and it is in the effects list.
