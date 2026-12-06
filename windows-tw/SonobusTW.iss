; SonobusTW Windows installer (Inno Setup 6 script)
; Built automatically by build-windows.bat when Inno Setup is installed.
; build-windows.bat passes:  /DAppVersion=1.7.2-TWnn  /DSourceDir=<folder with {#AppName}.exe + READ ME>
;                            /DOutDir=<where to put the Setup.exe>  [/DIconFile=<icon.ico>]

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\dist-win\app"
#endif
#ifndef OutDir
  #define OutDir "..\dist-win"
#endif
; a test copy passes /DAppName=SonobusTWv<n>TM and /DOutName=<file name>: it installs as a
; separate program (own folder, own uninstall entry), next to a regular SonobusTW
#ifndef AppName
  #define AppName "SonobusTW"
#endif
#ifndef OutName
  #define OutName AppName + "-" + AppVersion + "-Setup"
#endif

[Setup]
; fixed id: lets newer SonobusTW installers update an existing installation
#if AppName == "SonobusTW"
AppId={{D172F7E1-7770-4FAB-B6BD-196528AD37DE}
#else
AppId=SonobusTW-testcopy-{#AppName}
#endif
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=SonobusTW (custom build of SonoBus)
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\{#AppName}.exe
UninstallDisplayName={#AppName}
OutputDir={#OutDir}
OutputBaseFilename={#OutName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; admin rights: to install into Program Files and allow SonobusTW through the firewall
PrivilegesRequired=admin
CloseApplications=yes
#ifdef IconFile
SetupIconFile={#IconFile}
#endif

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Shortcuts:"

[Files]
Source: "{#SourceDir}\{#AppName}.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\WebView2Loader.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#SourceDir}\READ ME FIRST.txt"; DestDir: "{app}"; Flags: ignoreversion isreadme
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppName}.exe"
Name: "{group}\{#AppName} - READ ME FIRST"; Filename: "{app}\READ ME FIRST.txt"
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Tasks: desktopicon

[Run]
; let SonobusTW through Windows Firewall (it needs incoming network audio)
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""{#AppName}"""; Flags: runhidden waituntilterminated
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall add rule name=""{#AppName}"" dir=in action=allow program=""{app}\{#AppName}.exe"" enable=yes profile=any"; Flags: runhidden waituntilterminated; StatusMsg: "Allowing {#AppName} through Windows Firewall..."
Filename: "{app}\{#AppName}.exe"; Description: "Start {#AppName} now"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""{#AppName}"""; Flags: runhidden waituntilterminated; RunOnceId: "RemoveFirewallRule"

; Your SonobusTW settings (%APPDATA%\SonoBus\SonobusTW.settings) are kept when uninstalling.
