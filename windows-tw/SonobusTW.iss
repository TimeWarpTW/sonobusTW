; SonobusTW Windows installer (Inno Setup 6 script)
; Built automatically by build-windows.bat when Inno Setup is installed.
; build-windows.bat passes:  /DAppVersion=1.7.2-TWnn  /DSourceDir=<folder with SonobusTW.exe + READ ME>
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

[Setup]
; fixed id: lets newer SonobusTW installers update an existing installation
AppId={{D172F7E1-7770-4FAB-B6BD-196528AD37DE}
AppName=SonobusTW
AppVersion={#AppVersion}
AppVerName=SonobusTW {#AppVersion}
AppPublisher=SonobusTW (custom build of SonoBus)
DefaultDirName={autopf}\SonobusTW
DefaultGroupName=SonobusTW
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\SonobusTW.exe
UninstallDisplayName=SonobusTW
OutputDir={#OutDir}
OutputBaseFilename=SonobusTW-{#AppVersion}-Setup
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
Source: "{#SourceDir}\SonobusTW.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\READ ME FIRST.txt"; DestDir: "{app}"; Flags: ignoreversion isreadme
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[Icons]
Name: "{group}\SonobusTW"; Filename: "{app}\SonobusTW.exe"
Name: "{group}\SonobusTW - READ ME FIRST"; Filename: "{app}\READ ME FIRST.txt"
Name: "{group}\Uninstall SonobusTW"; Filename: "{uninstallexe}"
Name: "{autodesktop}\SonobusTW"; Filename: "{app}\SonobusTW.exe"; Tasks: desktopicon

[Run]
; let SonobusTW through Windows Firewall (it needs incoming network audio)
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""SonobusTW"""; Flags: runhidden waituntilterminated
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall add rule name=""SonobusTW"" dir=in action=allow program=""{app}\SonobusTW.exe"" enable=yes profile=any"; Flags: runhidden waituntilterminated; StatusMsg: "Allowing SonobusTW through Windows Firewall..."
Filename: "{app}\SonobusTW.exe"; Description: "Start SonobusTW now"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""SonobusTW"""; Flags: runhidden waituntilterminated; RunOnceId: "RemoveFirewallRule"

; Your SonobusTW settings (%APPDATA%\SonoBus\SonobusTW.settings) are kept when uninstalling.
