; The ArtFreq and ArtFreq Pro installers for Windows (by AnyMeans), for Inno Setup 6.3 or later.
;
;   ISCC /DAppVersion=<version> [/DPro] [/DBuildDir=<build-dir>] [/O<output-dir>] installer\windows\ArtFreq.iss
;
; One script, two installers, one per product the store sells:
;   (no /DPro)  ArtFreq-<version>-Windows.exe, "ArtFreq": the instrument only, ArtFreq.vst3.
;   /DPro       ArtFreq-Pro-<version>-Windows.exe, "ArtFreq Pro": ArtFreq.vst3 (the instrument)
;               and "ArtFreq FX.vst3" (the effect), a choice of the two (both on by default).
; Each (in out\ unless /O says otherwise) is a standard Windows installer with a welcome page, the
; licence (installer\legal\EULA.txt), the privacy policy (PRIVACY.txt), ArtFreq Pro's choice of
; plug-ins, and a last page with the first steps. The plug-ins go into
; C:\Program Files\Common Files\VST3, the folder the VST3 standard fixes for 64-bit plug-ins (so
; there is no folder to choose), and an uninstaller is registered under Settings > Apps (Installed
; apps). The uninstaller, its log, the EULA and the privacy policy live in
; C:\Program Files\AnyMeans\ArtFreq, never in the VST3 folder.
;
; Both installers have the same AppId and the same uninstaller folder, so there is one entry,
; "ArtFreq", under Installed apps, whatever was installed with which: ArtFreq Pro installed over
; ArtFreq adds ArtFreq FX, and either upgrades what the other installed. Setup replaces the
; uninstaller and appends to its log (UninstallLogMode=append), so the one uninstaller removes
; every bundle either installer put there.
;
; <build-dir> is a CMake build folder with a Release build of the ArtFreq target (and, for /DPro,
; the ArtFreqFX target); default: build\ at the top of the repository. CI passes the version from
; CMakeLists.txt (project(ArtFreq VERSION x.y.z)). The installers are not code-signed, so Windows
; SmartScreen warns before running them ("Windows protected your PC": More info, then Run anyway).
;
; Silent, as CI runs them: ArtFreq-<version>-Windows.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
; /LOG="install.log" (ArtFreq Pro: both plug-ins, unless /COMPONENTS="artfreq" says otherwise);
; the uninstaller (unins000.exe) takes the same switches.

#if Ver < EncodeVer(6, 3, 0, 0)
  #error Inno Setup 6.3 or later is needed (for x64compatible).
#endif

#ifndef AppVersion
  #error Pass the version: ISCC /DAppVersion=x.y.z ArtFreq.iss (CI takes it from CMakeLists.txt).
#endif

#ifndef BuildDir
  #define BuildDir AddBackslash(SourcePath) + "..\..\build"
#endif

; The edition's name, in the wizard and in the file's details. (/DPro also decides the output
; file's name, ArtFreq FX's sections and the wizard's words below.)
#ifdef Pro
  #define Edition "ArtFreq Pro"
#else
  #define Edition "ArtFreq"
#endif

; The two bundles as CMake builds them (the effect's name has a space).
#define ArtFreqBundle BuildDir + "\ArtFreq_artefacts\Release\VST3\ArtFreq.vst3"
#define ArtFreqFXBundle BuildDir + "\ArtFreqFX_artefacts\Release\VST3\ArtFreq FX.vst3"

#if !FileExists(ArtFreqBundle + "\Contents\x86_64-win\ArtFreq.vst3")
  #error ArtFreq.vst3 is not built: build the ArtFreq target in Release first (or pass /DBuildDir=...).
#endif
#ifdef Pro
  #if !FileExists(ArtFreqFXBundle + "\Contents\x86_64-win\ArtFreq FX.vst3")
    #error ArtFreq FX.vst3 is not built: build the ArtFreqFX target in Release first (or pass /DBuildDir=...).
  #endif
#endif

[Setup]
; The installers' identity, the same in both editions: Windows and Setup find an earlier ArtFreq or
; ArtFreq Pro by it (to upgrade it in place, with one entry under Installed apps and one
; uninstaller). It must never change. (The first brace is doubled: a single one would start an
; Inno Setup constant.)
AppId={{8D861029-3188-4297-B978-7DA3D9DD561A}
AppName={#Edition}
AppVersion={#AppVersion}
AppVerName={#Edition} {#AppVersion}
AppPublisher=AnyMeans Audio
AppPublisherURL=https://anymeansaudio.com
AppSupportURL=mailto:support@anymeansaudio.com
AppContact=support@anymeansaudio.com
AppCopyright=Copyright (c) 2026 AnyMeans Audio
VersionInfoVersion={#AppVersion}
VersionInfoCompany=AnyMeans
VersionInfoDescription={#Edition} installer
VersionInfoProductName={#Edition}

; 64-bit plug-ins only: x64 Windows, or Windows 11 on Arm (which runs x64 hosts and plug-ins).
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin

; The uninstaller's folder, the same in both editions. The plug-ins go to the VST3 folder
; ([Files]), so there is nothing to choose: no folder page, no Start menu page.
DefaultDirName={commonpf64}\AnyMeans\ArtFreq
UsePreviousAppDir=no
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
; One entry under Installed apps for whatever either edition installed, under the same name.
UninstallDisplayName=ArtFreq
UninstallDisplayIcon={uninstallexe}
; Over an earlier install (either edition): replace the uninstaller and add to its log, so that it
; removes what every install put there (the default, spelled out: the editions rely on it).
UninstallLogMode=append
; ArtFreq Pro offers both plug-ins every time: an earlier choice is not carried over, so ArtFreq
; Pro installed over ArtFreq (which had no ArtFreq FX to choose) installs ArtFreq FX too.
UsePreviousSetupType=no

; A DAW with a plug-in loaded holds its DLL (named .vst3, not .dll): find such a DAW and offer to
; close it, but do not start it again by itself afterwards (the last page says to rescan).
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll,*.chm,*.vst3
RestartApplications=no

LicenseFile=..\legal\EULA.txt
; The privacy policy, on its own page after the licence (and before ArtFreq Pro's components).
InfoBeforeFile=..\legal\PRIVACY.txt
WizardStyle=modern
; Several sizes of each picture (made by make-images.py): Setup picks the one nearest the size
; its window needs on this screen.
WizardImageFile=images\wizard-164x314.bmp,images\wizard-202x386.bmp,images\wizard-240x459.bmp,images\wizard-315x604.bmp,images\wizard-416x797.bmp,images\wizard-534x1022.bmp
WizardSmallImageFile=images\small-58.bmp,images\small-71.bmp,images\small-85.bmp,images\small-97.bmp,images\small-112.bmp,images\small-124.bmp,images\small-147.bmp,images\small-159.bmp
SetupIconFile=images\ArtFreq.ico
; Always write a log to %TEMP% (Setup Log <date>.txt), for support.
SetupLogging=yes

OutputDir=..\..\out
#ifdef Pro
OutputBaseFilename=ArtFreq-Pro-{#AppVersion}-Windows
#else
OutputBaseFilename=ArtFreq-{#AppVersion}-Windows
#endif
Compression=lzma2/max
SolidCompression=yes

#ifdef Pro
[Types]
Name: "full"; Description: "Both plug-ins"
Name: "custom"; Description: "Only the plug-ins chosen below"; Flags: iscustom

[Components]
Name: "artfreq"; Description: "ArtFreq (instrument), for MIDI and instrument tracks"; Types: full
Name: "artfreqfx"; Description: "ArtFreq FX (audio effect), for audio tracks, buses and the master"; Types: full
#endif

[InstallDelete]
; First, before anything is copied: each plug-in's earlier copy goes whole, so no file of an
; older version stays inside the new bundle, and so do the bundles from before 0.4, when the
; plug-ins were called FreqArt and FreqArt FX. Those have the same plug-in IDs (old projects open
; with ArtFreq), so a DAW would list each plug-in twice. A plug-in left out (or, for ArtFreq's
; installer, ArtFreq FX) keeps its copy.
#ifdef Pro
Type: filesandordirs; Name: "{commoncf64}\VST3\ArtFreq.vst3"; Components: artfreq
Type: filesandordirs; Name: "{commoncf64}\VST3\FreqArt.vst3"; Components: artfreq
Type: filesandordirs; Name: "{commoncf64}\VST3\ArtFreq FX.vst3"; Components: artfreqfx
Type: filesandordirs; Name: "{commoncf64}\VST3\FreqArt FX.vst3"; Components: artfreqfx
#else
Type: filesandordirs; Name: "{commoncf64}\VST3\ArtFreq.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\FreqArt.vst3"
#endif

[Files]
; Each bundle is a folder: <name>.vst3\Contents\x86_64-win\<name>.vst3 (the 64-bit DLL) and
; Contents\Resources\moduleinfo.json. Copied whole, always (no version comparison).
#ifdef Pro
Source: "{#ArtFreqBundle}\*"; DestDir: "{commoncf64}\VST3\ArtFreq.vst3"; Components: artfreq; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#ArtFreqFXBundle}\*"; DestDir: "{commoncf64}\VST3\ArtFreq FX.vst3"; Components: artfreqfx; Flags: ignoreversion recursesubdirs createallsubdirs
#else
Source: "{#ArtFreqBundle}\*"; DestDir: "{commoncf64}\VST3\ArtFreq.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
#endif
; The licence agreement and the privacy policy, beside the uninstaller.
Source: "..\legal\EULA.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\legal\PRIVACY.txt"; DestDir: "{app}"; Flags: ignoreversion

[UninstallDelete]
; The uninstaller removes what it installed; these make sure nothing of the bundles stays in the
; VST3 folder even if something was added inside them. Each install adds its own lines to the
; uninstaller's log, so after ArtFreq and then ArtFreq Pro (or the reverse) it removes both
; bundles. The activation, in C:\ProgramData\AnyMeans\Licenses.json, is not ArtFreq's to delete:
; it is shared by every AnyMeans plug-in, and keeping it means a reinstall is still activated.
#ifdef Pro
Type: filesandordirs; Name: "{commoncf64}\VST3\ArtFreq.vst3"; Components: artfreq
Type: filesandordirs; Name: "{commoncf64}\VST3\ArtFreq FX.vst3"; Components: artfreqfx
#else
Type: filesandordirs; Name: "{commoncf64}\VST3\ArtFreq.vst3"
#endif

[Messages]
#ifdef Pro
WelcomeLabel1=Welcome to ArtFreq Pro
WelcomeLabel2=ArtFreq by AnyMeans Audio turns words, pictures and brush strokes into sound. Look at that sound in a spectrogram (an analyser such as MiniMeters) and you see your drawing.%n%nArtFreq Pro is two plug-ins from the same code, for 64-bit VST3 hosts such as Ableton Live, FL Studio, Reaper, Cubase, Studio One and Bitwig:%n%n- ArtFreq, an instrument for MIDI tracks: it plays the drawing.%n- ArtFreq FX, an audio effect for audio tracks, buses and the master: it carves the drawing into your song.%n%nClose your DAW before you continue.
SelectComponentsDesc=Which plug-ins should be installed?
SelectComponentsLabel2=Both are installed by default; clear one to leave it out. They go into C:\Program Files\Common Files\VST3, where VST3 hosts look for plug-ins.
FinishedHeadingLabel=ArtFreq Pro is installed
FinishedLabelNoIcons=Open your DAW and rescan plug-ins. ArtFreq is under instruments, ArtFreq FX under audio effects.%n%nAbleton Live: Preferences (Settings in Live 12) > Plug-ins > Use VST3 Plug-In System Folders: On, then Rescan.%n%nThen open the plug-in's window and activate it with the key from your purchase email (once per computer; your ArtFreq Pro key activates both plug-ins).
#else
WelcomeLabel1=Welcome to ArtFreq
WelcomeLabel2=ArtFreq by AnyMeans Audio turns words, pictures and brush strokes into sound. Look at that sound in a spectrogram (an analyser such as MiniMeters) and you see your drawing.%n%nThis installs ArtFreq, an instrument for MIDI tracks that plays the drawing, for 64-bit VST3 hosts such as Ableton Live, FL Studio, Reaper, Cubase, Studio One and Bitwig.%n%nClose your DAW before you continue.
FinishedHeadingLabel=ArtFreq is installed
FinishedLabelNoIcons=Open your DAW and rescan plug-ins. ArtFreq is under instruments: put it on an instrument (MIDI) track.%n%nAbleton Live: Preferences (Settings in Live 12) > Plug-ins > Use VST3 Plug-In System Folders: On, then Rescan.%n%nThen open ArtFreq's window and activate it with the key from your purchase email (once per computer).
#endif

[Code]
#ifdef Pro
{ Installing nothing is not a choice. }
function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if (CurPageID = wpSelectComponents) and (WizardSelectedComponents(False) = '') then begin
    SuppressibleMsgBox('Choose at least one plug-in: ArtFreq, ArtFreq FX or both.', mbError, MB_OK, IDOK);
    Result := False;
  end;
end;
#endif

{ The Ready page says where the plug-ins go (the folder Setup would show is only the
  uninstaller's). }
function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo,
  MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := 'Plug-ins, into ' + ExpandConstant('{commoncf64}\VST3') + ':' + NewLine;
#ifdef Pro
  if WizardIsComponentSelected('artfreq') then
    Result := Result + Space + 'ArtFreq.vst3 (the instrument)' + NewLine;
  if WizardIsComponentSelected('artfreqfx') then
    Result := Result + Space + 'ArtFreq FX.vst3 (the audio effect)' + NewLine;
#else
  Result := Result + Space + 'ArtFreq.vst3 (the instrument)' + NewLine;
#endif
  Result := Result + Space + 'An earlier ArtFreq (or FreqArt) there is replaced.' + NewLine +
    NewLine + 'Uninstaller:' + NewLine +
    Space + ExpandConstant('{app}') + NewLine +
    Space + 'To remove ArtFreq later: Settings > Apps.';
end;
