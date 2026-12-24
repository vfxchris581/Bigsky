#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
[Setup]
AppId={{6E7B7C1E-4C0B-4B51-9B0A-7D2B8F1F52A6}
AppName=Firmament
AppVersion={#AppVersion}
AppPublisher=VFX Audio
DefaultDirName={autopf}\Firmament
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.14393
OutputBaseFilename=Firmament-{#AppVersion}-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\Firmament.exe
[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom
Name: "app"; Description: "Standalone application"; Types: full custom
[Files]
Source: "{#BuildDir}\VST3\Firmament.vst3\*"; DestDir: "{commoncf64}\VST3\Firmament.vst3"; Flags: recursesubdirs ignoreversion; Components: vst3
Source: "{#BuildDir}\Standalone\Firmament.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
[Icons]
Name: "{autoprograms}\Firmament"; Filename: "{app}\Firmament.exe"; Components: app
[UninstallDelete]
Type: dirifempty; Name: "{commoncf64}\VST3\Firmament.vst3"
