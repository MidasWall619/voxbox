; Inno Setup script for the RSP-550 installer. Built by CI with:
;   iscc /DAppVersion=x.y.z /DSrc=<artefacts Release dir> /DOutDir=<dir> RSP550.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

[Setup]
AppId={{6A0E5B7E-2C55-4F1B-9B0B-5505505505A1}
AppName=RSP-550
AppVersion={#AppVersion}
AppPublisher=RSP550 Project
DefaultDirName={autopf}\RSP-550
DefaultGroupName=RSP-550
DisableProgramGroupPage=yes
OutputDir={#OutDir}
OutputBaseFilename=RSP-550-{#AppVersion}-Windows-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=RSP-550 {#AppVersion}

[Types]
Name: "full"; Description: "VST3 plug-in and standalone app"
Name: "custom"; Description: "Choose"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (Common Files\VST3)"; Types: full custom
Name: "app"; Description: "Standalone app"; Types: full custom

[Files]
Source: "{#Src}\VST3\RSP-550.vst3\*"; DestDir: "{commoncf64}\VST3\RSP-550.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Src}\Standalone\RSP-550.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{group}\RSP-550"; Filename: "{app}\RSP-550.exe"; Components: app
Name: "{group}\Uninstall RSP-550"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\RSP-550.exe"; Description: "Open the RSP-550 app"; Flags: nowait postinstall skipifsilent unchecked; Components: app
