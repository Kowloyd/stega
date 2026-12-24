; Inno Setup script. BuildDir is passed on the command line by the workflow.
[Setup]
AppName=STREGA TRIPLE
AppVersion=1.0.0
AppPublisher=Strega Triple Project
DefaultDirName={autopf}\STREGA TRIPLE
DefaultGroupName=STREGA TRIPLE
OutputBaseFilename=STREGA-TRIPLE-Windows-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2
[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full compact custom; Flags: fixed
Name: "app"; Description: "Standalone application"; Types: full
[Files]
Source: "{#BuildDir}\VST3\STREGA TRIPLE.vst3\*"; DestDir: "{commoncf64}\VST3\STREGA TRIPLE.vst3"; Flags: recursesubdirs ignoreversion; Components: vst3
Source: "{#BuildDir}\Standalone\STREGA TRIPLE.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
[Icons]
Name: "{group}\STREGA TRIPLE"; Filename: "{app}\STREGA TRIPLE.exe"; Components: app
