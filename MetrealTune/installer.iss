[Setup]
AppName=Metreal Tune
AppVersion=0.5.0
AppPublisher=Metreal
DefaultDirName={autopf}\Metreal\Metreal Tune
DisableProgramGroupPage=yes
OutputDir=..\installer-out
OutputBaseFilename=MetrealTune-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes

[Files]
Source: "..\build\MetrealTune_artefacts\Release\VST3\Metreal Tune.vst3\*"; DestDir: "{commoncf64}\VST3\Metreal Tune.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "..\build\MetrealTune_artefacts\Release\Standalone\Metreal Tune.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Metreal Tune"; Filename: "{app}\Metreal Tune.exe"
