#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
[Setup]
AppId={{B3D94A70-52C6-4E1F-8A27-C1E60F7D9B45}
AppName=Gravewake
AppVersion={#AppVersion}
AppPublisher=VFX Audio
DefaultDirName={autopf}\Gravewake
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.14393
OutputBaseFilename=Gravewake-{#AppVersion}-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\Gravewake.exe
[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom
Name: "app"; Description: "Standalone application"; Types: full custom
[Files]
Source: "{#BuildDir}\VST3\Gravewake.vst3\*"; DestDir: "{commoncf64}\VST3\Gravewake.vst3"; Flags: recursesubdirs ignoreversion; Components: vst3
Source: "{#BuildDir}\Standalone\Gravewake.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
[Icons]
Name: "{autoprograms}\Gravewake"; Filename: "{app}\Gravewake.exe"; Components: app
[UninstallDelete]
Type: dirifempty; Name: "{commoncf64}\VST3\Gravewake.vst3"
