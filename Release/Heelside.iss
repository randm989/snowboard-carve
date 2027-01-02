; The installer, which is the updater too: run over an older version it takes that one's files away, puts its own there
; and leaves everything the player made. release.ps1 builds it with Inno Setup (https://jrsoftware.org/isinfo.php).
;
;   ISCC /DVersion=240 /DSource=<the packaged game> /DOutput=<folder> Release\Heelside.iss
;
; <the packaged game>\files.txt lists what is in there, a line for each file: its SHA-256, a space and its path.
; It is installed as well, so that the next version knows what belongs to this one. Anything that is not on that list
; (saves, ride logs, players' own levels) is never touched.
;
; The game starts an update itself with  /SILENT /UPDATE=1  and closes. The new version is then started at the end.

#ifndef Version
	#error Say which version this is, with /DVersion=
#endif
#ifndef Exe
	#define Exe "Heelside.exe"
#endif
#define Runtime "Engine\Extras\Redist\en-us\UEPrereqSetup_x64.exe"
#define Uninstaller "{1F0B6B52-6C5B-4B1C-9C0B-4E1B6C5D7A21}"

[Setup]
; Windows and later versions find this one by it, so it must never change.
AppId={{#Uninstaller}
AppName=Heelside
AppVersion={#Version}
AppVerName=Heelside
; For this player only, which needs no administrator. The game writes saves and reports beside itself, and can here.
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\Heelside
DisableDirPage=auto
; After an uninstall the levels are still there, which is meant to be.
DirExistsWarning=no
DisableProgramGroupPage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#Output}
OutputBaseFilename=Heelside-Setup-{#Version}
SetupIconFile=..\Build\Windows\Application.ico
UninstallDisplayIcon={app}\{#Exe}
WizardStyle=modern
; Unreal has packed the big files already, so trying harder takes long and saves little.
Compression=lzma2/fast
SolidCompression=no

[Tasks]
Name: desktop; Description: "Put Heelside on the desktop"

[Files]
Source: "{#Source}\files.txt"; Flags: dontcopy
; Levels stay behind after an uninstall, as the player may have changed them.
Source: "{#Source}\*"; DestDir: "{app}"; Excludes: "\SnowboardCarve\Levels\*"; Flags: ignoreversion recursesubdirs
Source: "{#Source}\SnowboardCarve\Levels\*"; DestDir: "{app}\SnowboardCarve\Levels"; Flags: ignoreversion recursesubdirs uninsneveruninstall

[Icons]
Name: "{autoprograms}\Heelside"; Filename: "{app}\{#Exe}"; WorkingDir: "{app}"
Name: "{autodesktop}\Heelside"; Filename: "{app}\{#Exe}"; WorkingDir: "{app}"; Tasks: desktop

[Run]
; Microsoft's part that the game needs. Most computers have it; where it is missing, Windows asks for permission once.
Filename: "{app}\{#Runtime}"; Parameters: "/quiet /norestart"; Verb: runas; StatusMsg: "Installing Microsoft Visual C++..."; Flags: shellexec waituntilterminated skipifdoesntexist; Check: NeedsRuntime
Filename: "{app}\{#Exe}"; WorkingDir: "{app}"; Description: "Ride now"; Flags: nowait postinstall skipifsilent
Filename: "{app}\{#Exe}"; WorkingDir: "{app}"; Flags: nowait; Check: IsUpdate

[Code]
const
	Running = 'HeelsideRunning'; { the game holds this while it runs, see GameUpdate.cpp }
	LevelsAt = 'SnowboardCarve\Levels\';

function IsUpdate: Boolean;
begin
	Result := ExpandConstant('{param:UPDATE|0}') = '1';
end;

{ The game is built with Visual C++ 14.50, and its runtime may not be older than that. }
function NeedsRuntime: Boolean;
var
	Major, Minor: Cardinal;
begin
	Result := not (RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Major', Major)
		and RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Minor', Minor)
		and ((Major > 14) or ((Major = 14) and (Minor >= 50))));
end;

function InitializeSetup: Boolean;
var
	Installed: String;
begin
	Result := True;
	if RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#Uninstaller}_is1', 'DisplayVersion', Installed) then
		if StrToIntDef(Installed, 0) > {#Version} then
			Result := SuppressibleMsgBox('You already have a newer version of Heelside (' + Installed + '). This one is {#Version}.' + #13#10#13#10 + 'Go back to the older one?', mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES;
end;

{ A game that has just started its own update needs a moment to close. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
	Tries: Integer;
begin
	Result := '';
	Tries := 0;
	while CheckForMutexes(Running) and IsUpdate and (Tries < 120) do
	begin
		Sleep(250);
		Tries := Tries + 1;
	end;
	if CheckForMutexes(Running) then
		Result := 'Heelside is still running. Close it, then go back and try again.';
end;

{ One line of files.txt. }
function Split(const Line: String; var Hash, Path: String): Boolean;
begin
	Hash := Copy(Line, 1, 64);
	Path := Copy(Line, 66, Length(Line));
	Result := (Length(Line) > 65) and (Pos('..', Path) = 0) and (Pos(':', Path) = 0);
end;

function IsLevel(const Path: String): Boolean;
begin
	Result := CompareText(Copy(Path, 1, Length(LevelsAt)), LevelsAt) = 0;
end;

function HashIn(const Lines: TArrayOfString; const Wanted: String): String;
var
	I: Integer;
	Hash, Path: String;
begin
	Result := '';
	for I := 0 to GetArrayLength(Lines) - 1 do
		if Split(Lines[I], Hash, Path) and (CompareText(Path, Wanted) = 0) then
		begin
			Result := Hash;
			exit;
		end;
end;

{ A level of ours that the player has changed moves aside, and is in the game's list under its new name. }
procedure KeepAside(const At: String);
var
	Base, Aside: String;
	Number: Integer;
begin
	Base := Copy(At, 1, Length(At) - Length(ExtractFileExt(At))) + '-mine';
	Aside := Base + ExtractFileExt(At);
	Number := 2;
	while FileExists(Aside) do
	begin
		Aside := Base + '-' + IntToStr(Number) + ExtractFileExt(At);
		Number := Number + 1;
	end;
	if not RenameFile(At, Aside) then
		RaiseException('Could not keep your level ' + At);
end;

procedure TakeOldAway;
var
	Old, New: TArrayOfString;
	I: Integer;
	Hash, Path, At, Now: String;
begin
	ExtractTemporaryFile('files.txt');
	LoadStringsFromFile(ExpandConstant('{tmp}\files.txt'), New);
	LoadStringsFromFile(ExpandConstant('{app}\files.txt'), Old); { none at the first install }
	for I := 0 to GetArrayLength(New) - 1 do
		if Split(New[I], Hash, Path) and IsLevel(Path) then
		begin
			At := ExpandConstant('{app}\') + Path;
			if FileExists(At) then
			begin
				Now := GetSHA256OfFile(At);
				if (CompareText(Now, Hash) <> 0) and (CompareText(Now, HashIn(Old, Path)) <> 0) then
					KeepAside(At);
			end;
		end;
	for I := 0 to GetArrayLength(Old) - 1 do
		if Split(Old[I], Hash, Path) then
		begin
			At := ExpandConstant('{app}\') + Path;
			if FileExists(At) then
				if not IsLevel(Path) or (CompareText(GetSHA256OfFile(At), Hash) = 0) then
				begin
					DeleteFile(At);
					RemoveDir(ExtractFileDir(At)); { only goes if it is empty now }
				end;
		end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
	if CurStep = ssInstall then
		TakeOldAway;
end;
