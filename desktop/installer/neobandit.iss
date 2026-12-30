; SPDX-License-Identifier: GPL-3.0-or-later
; NeoBandit's installer for Windows, for the current user or, as administrator, for everyone. Made on Windows by Inno Setup 7:
;   ISCC /DApp=FOLDER [/DTest] /O"OUTPUT FOLDER" neobandit.iss
; App: the full path of the extracted zip. Test: with the red icon.
; NeoBandit-windows-setup.exe /VERYSILENT installs it without asking anything: /ALLUSERS for everyone, /DIR=FOLDER somewhere else.

[Setup]
AppId=NeoBandit
AppName=NeoBandit
AppVersion={#GetStringFileInfo(App + "\NeoBandit.exe", "FileVersion")}
AppVerName=NeoBandit
AppPublisher=DCXZero
AppPublisherURL=https://github.com/DCXZero/NeoBandit
VersionInfoVersion={#GetVersionNumbersString(App + "\NeoBandit.exe")}
OutputBaseFilename=NeoBandit-windows-setup
SetupArchitecture=x64
; Qt's.
MinVersion=10.0.17763
PrivilegesRequired=lowest
; Asks who it's for. Updates don't: they do what the last one did.
PrivilegesRequiredOverridesAllowed=dialog
; Program Files, or AppData\Local\Programs.
DefaultDirName={autopf}\NeoBandit
DisableProgramGroupPage=yes
DisableReadyPage=yes
; The app makes it (main.cpp): neither this nor the uninstaller goes on while the app is open.
AppMutex=NeoBandit
CloseApplications=no
UninstallDisplayIcon={app}\NeoBandit.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern dynamic windows11
; Inno Setup's own is 120, mostly empty with so little to show.
WizardSizePercent=100
WizardImageFile=side.png
WizardImageFileDynamicDark=side.png
WizardSmallImageFile=corner.png
WizardSmallImageFileDynamicDark=corner.png
#ifdef Test
SetupIconFile=..\src\windows\neobandit-test.ico
#else
SetupIconFile=..\src\windows\neobandit.ico
#endif
; Windows' language, or English, the first one.
ShowLanguageDialog=no

[Tasks]
Name: desktop; Description: "{cm:CreateDesktopIcon}"

[InstallDelete]
; An update may come without some of the last version's.
Type: files; Name: "{app}\cores\*_libretro.dll"

[Files]
Source: "{#App}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{autoprograms}\NeoBandit"; Filename: "{app}\NeoBandit.exe"
Name: "{autodesktop}\NeoBandit"; Filename: "{app}\NeoBandit.exe"; Tasks: desktop

[Run]
Filename: "{app}\NeoBandit.exe"; Description: "{cm:LaunchProgram,NeoBandit}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; What the app downloads or makes again (DataFolder's local folder), of the user who uninstalls it. When it can't write in Documents, the saves are here too,
; and they stay.
Type: filesandordirs; Name: "{localappdata}\NeoBandit\covers"
Type: filesandordirs; Name: "{localappdata}\NeoBandit\cache"
Type: files; Name: "{localappdata}\NeoBandit\games.sqlite*"
Type: files; Name: "{localappdata}\NeoBandit\drive.json"
Type: files; Name: "{localappdata}\NeoBandit\vulkan-starts.txt"
Type: files; Name: "{localappdata}\NeoBandit\starting.txt"
Type: files; Name: "{localappdata}\NeoBandit\log.txt"
Type: files; Name: "{localappdata}\NeoBandit\log-crash.txt"
Type: dirifempty; Name: "{localappdata}\NeoBandit"

[Code]
// "Browse..." opens Windows' own folder window, the app's too, instead of Inno Setup's tree.
type
  // Only what's used of them: the others keep their places.
  IShellItem = interface(IUnknown)
    '{43826D1E-E718-42EE-BC55-A1E261C37BFE}'
    procedure BindToHandler;
    procedure GetParent;
    function GetDisplayName(Kind: Cardinal): NativeInt; safecall;
  end;

  IFileDialog = interface(IUnknown)
    '{42F85136-DB7E-439C-85F1-E4075D135FC8}'
    procedure Show(Owner: HWND); safecall;
    procedure SetFileTypes;
    procedure SetFileTypeIndex;
    procedure GetFileTypeIndex;
    procedure Advise;
    procedure Unadvise;
    procedure SetOptions(Options: Cardinal); safecall;
    function GetOptions: Cardinal; safecall;
    procedure SetDefaultFolder;
    procedure SetFolder(Folder: IShellItem); safecall;
    procedure GetFolder;
    procedure GetCurrentSelection;
    procedure SetFileName;
    procedure GetFileName;
    procedure SetTitle;
    procedure SetOkButtonLabel;
    procedure SetFileNameLabel;
    function GetResult: IShellItem; safecall;
  end;

function SHCreateItemFromParsingName(Path: String; Context: NativeInt; var Kind: TGUID; out Item: IShellItem): HResult;
  external 'SHCreateItemFromParsingName@shell32.dll stdcall';
procedure CoTaskMemFree(Memory: NativeInt);
  external 'CoTaskMemFree@ole32.dll stdcall';

const
  FOS_PICKFOLDERS = $20;
  FOS_FORCEFILESYSTEM = $40;
  SIGDN_FILESYSPATH = $80058000;

// Asks for a folder, starting in Start. Empty: none was chosen.
function AskFolder(Start: String): String;
var
  Dialog: IFileDialog;
  Item: IShellItem;
  Kind: TGUID;
  Name: NativeInt;
begin
  Result := '';
  Dialog := IFileDialog(CreateComObject(StringToGUID('{DC1C5A9C-E88A-4DDE-A5A1-60F82A20AEF7}')));
  Dialog.SetOptions(Dialog.GetOptions or FOS_PICKFOLDERS or FOS_FORCEFILESYSTEM);
  Kind := StringToGUID('{43826D1E-E718-42EE-BC55-A1E261C37BFE}');
  if SHCreateItemFromParsingName(Start, 0, Kind, Item) = 0 then Dialog.SetFolder(Item);
  try
    Dialog.Show(WizardForm.Handle);
  except
    // Canceled.
    exit;
  end;
  Name := Dialog.GetResult.GetDisplayName(SIGDN_FILESYSPATH);
  Result := CastIntegerToString(Name);
  CoTaskMemFree(Name);
end;

procedure BrowseClick(Sender: TObject);
var
  Start, Folder: String;
begin
  // The nearest one that exists.
  Start := RemoveBackslashUnlessRoot(WizardForm.DirEdit.Text);
  while (Start <> '') and not DirExists(Start) and (ExtractFileDir(Start) <> Start) do Start := ExtractFileDir(Start);
  try
    Folder := AskFolder(Start);
  except
    Folder := Start;
    if not BrowseForFolder(SetupMessage(msgBrowseDialogLabel), Folder, True) then exit;
  end;
  if Folder = '' then exit;
  // In a folder of its own, never among other files.
  if CompareText(ExtractFileName(Folder), 'NeoBandit') <> 0 then Folder := AddBackslash(Folder) + 'NeoBandit';
  WizardForm.DirEdit.Text := Folder;
end;

procedure InitializeWizard;
begin
  WizardForm.DirBrowseButton.OnClick := @BrowseClick;
end;

[Languages]
; The app's. The ones in languages\ are Inno Setup's unofficial translations; what they lack is in English.
Name: en; MessagesFile: "compiler:Default.isl"
Name: af; MessagesFile: "compiler:Default.isl,languages\Afrikaans.isl"
Name: ar; MessagesFile: "compiler:Languages\Arabic.isl"
Name: ca; MessagesFile: "compiler:Languages\Catalan.isl"
Name: cs; MessagesFile: "compiler:Languages\Czech.isl"
Name: da; MessagesFile: "compiler:Languages\Danish.isl"
Name: de; MessagesFile: "compiler:Languages\German.isl"
Name: el; MessagesFile: "compiler:Default.isl,languages\Greek.isl"
Name: es; MessagesFile: "compiler:Languages\Spanish.isl"
Name: fi; MessagesFile: "compiler:Languages\Finnish.isl"
Name: fr; MessagesFile: "compiler:Languages\French.isl"
Name: he; MessagesFile: "compiler:Languages\Hebrew.isl"
Name: hu; MessagesFile: "compiler:Languages\Hungarian.isl"
Name: it; MessagesFile: "compiler:Languages\Italian.isl"
Name: ja; MessagesFile: "compiler:Languages\Japanese.isl"
Name: ko; MessagesFile: "compiler:Languages\Korean.isl"
Name: nb; MessagesFile: "compiler:Languages\Norwegian.isl"
Name: nl; MessagesFile: "compiler:Languages\Dutch.isl"
Name: pl; MessagesFile: "compiler:Languages\Polish.isl"
Name: ptbr; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: pt; MessagesFile: "compiler:Languages\Portuguese.isl"
Name: ro; MessagesFile: "compiler:Default.isl,languages\Romanian.isl"
Name: ru; MessagesFile: "compiler:Languages\Russian.isl"
Name: sr; MessagesFile: "compiler:Default.isl,languages\SerbianCyrillic.isl"
Name: sv; MessagesFile: "compiler:Languages\Swedish.isl"
Name: tr; MessagesFile: "compiler:Languages\Turkish.isl"
Name: uk; MessagesFile: "compiler:Languages\Ukrainian.isl"
Name: vi; MessagesFile: "compiler:Default.isl,languages\Vietnamese.isl"
Name: zhs; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
Name: zht; MessagesFile: "compiler:Languages\ChineseTraditional.isl"

[Messages]
en.ConfirmUninstall=Remove %1 from this computer?%n%nYour games, saves and settings, in Documents > NeoBandit, will stay.
af.ConfirmUninstall=Verwyder %1 van hierdie rekenaar?%n%nJou speletjies, gestoorde spele en instellings, in Dokumente > NeoBandit, sal bly.
ar.ConfirmUninstall=هل تريد إزالة %1 من هذا الكمبيوتر؟%n%nستبقى ألعابك وملفات الحفظ والإعدادات الموجودة في المستندات > NeoBandit.
ca.ConfirmUninstall=Voleu suprimir %1 d'aquest ordinador?%n%nEls vostres jocs, partides i configuració, a Documents > NeoBandit, es conservaran.
cs.ConfirmUninstall=Odebrat %1 z tohoto počítače?%n%nVaše hry, uložené pozice a nastavení ve složce Dokumenty > NeoBandit zůstanou.
da.ConfirmUninstall=Vil du fjerne %1 fra denne computer?%n%nDine spil, gemte spil og indstillinger i Dokumenter > NeoBandit bliver liggende.
de.ConfirmUninstall=%1 von diesem Computer entfernen?%n%nIhre Spiele, Spielstände und Einstellungen unter Dokumente > NeoBandit bleiben erhalten.
el.ConfirmUninstall=Κατάργηση του %1 από αυτόν τον υπολογιστή;%n%nΤα παιχνίδια, οι αποθηκεύσεις και οι ρυθμίσεις σας, στα Έγγραφα > NeoBandit, θα παραμείνουν.
es.ConfirmUninstall=¿Quitar %1 de este equipo?%n%nTus juegos, partidas guardadas y ajustes, en Documentos > NeoBandit, se conservarán.
fi.ConfirmUninstall=Poistetaanko %1 tästä tietokoneesta?%n%nPelisi, tallennuksesi ja asetuksesi kansiossa Tiedostot > NeoBandit säilyvät.
fr.ConfirmUninstall=Supprimer %1 de cet ordinateur ?%n%nVos jeux, sauvegardes et paramètres, dans Documents > NeoBandit, seront conservés.
he.ConfirmUninstall=להסיר את %1 מהמחשב הזה?%n%nהמשחקים, השמירות וההגדרות שלך, בתיקייה מסמכים > NeoBandit, יישארו.
hu.ConfirmUninstall=Eltávolítja a következőt erről a számítógépről: %1?%n%nA játékai, mentései és beállításai a Dokumentumok > NeoBandit mappában megmaradnak.
it.ConfirmUninstall=Rimuovere %1 da questo computer?%n%nI tuoi giochi, salvataggi e impostazioni, in Documenti > NeoBandit, resteranno.
ja.ConfirmUninstall=このコンピューターから %1 を削除しますか？%n%n「ドキュメント」>「NeoBandit」にあるゲーム、セーブデータ、設定は残ります。
ko.ConfirmUninstall=이 컴퓨터에서 %1을(를) 제거할까요?%n%n문서 > NeoBandit에 있는 게임, 저장 파일, 설정은 그대로 남습니다.
nb.ConfirmUninstall=Vil du fjerne %1 fra denne datamaskinen?%n%nSpillene, lagringene og innstillingene dine i Dokumenter > NeoBandit blir værende.
nl.ConfirmUninstall=%1 van deze computer verwijderen?%n%nJe games, opgeslagen games en instellingen in Documenten > NeoBandit blijven staan.
pl.ConfirmUninstall=Usunąć %1 z tego komputera?%n%nTwoje gry, zapisy i ustawienia w folderze Dokumenty > NeoBandit pozostaną.
ptbr.ConfirmUninstall=Remover o %1 deste computador?%n%nSeus jogos, saves e configurações, em Documentos > NeoBandit, serão mantidos.
pt.ConfirmUninstall=Remover o %1 deste computador?%n%nOs seus jogos, gravações e definições, em Documentos > NeoBandit, serão mantidos.
ro.ConfirmUninstall=Eliminați %1 de pe acest computer?%n%nJocurile, salvările și setările din Documente > NeoBandit vor rămâne.
ru.ConfirmUninstall=Удалить %1 с этого компьютера?%n%nВаши игры, сохранения и настройки в папке Документы > NeoBandit останутся.
sr.ConfirmUninstall=Уклонити %1 са овог рачунара?%n%nВаше игре, сачуване позиције и подешавања у фасцикли Документи > NeoBandit остају.
sv.ConfirmUninstall=Vill du ta bort %1 från den här datorn?%n%nDina spel, sparfiler och inställningar i Dokument > NeoBandit finns kvar.
tr.ConfirmUninstall=%1 bu bilgisayardan kaldırılsın mı?%n%nBelgeler > NeoBandit içindeki oyunlarınız, kayıtlarınız ve ayarlarınız kalacak.
uk.ConfirmUninstall=Видалити %1 з цього комп'ютера?%n%nВаші ігри, збереження та налаштування в папці Документи > NeoBandit залишаться.
vi.ConfirmUninstall=Gỡ %1 khỏi máy tính này?%n%nTrò chơi, bản lưu và cài đặt của bạn trong Tài liệu > NeoBandit sẽ được giữ lại.
zhs.ConfirmUninstall=要从此电脑中移除 %1 吗？%n%n“文档”>“NeoBandit”中的游戏、存档和设置会保留。
zht.ConfirmUninstall=要從這部電腦移除 %1 嗎？%n%n「文件」>「NeoBandit」中的遊戲、存檔和設定會保留。
; In one line: Inno Setup's own ("Completing the NeoBandit Setup Wizard") take two.
en.FinishedHeadingLabel=NeoBandit is installed
af.FinishedHeadingLabel=NeoBandit is geïnstalleer
ar.FinishedHeadingLabel=تم تثبيت NeoBandit
ca.FinishedHeadingLabel=NeoBandit s'ha instal·lat
cs.FinishedHeadingLabel=NeoBandit je nainstalován
da.FinishedHeadingLabel=NeoBandit er installeret
de.FinishedHeadingLabel=NeoBandit ist installiert
el.FinishedHeadingLabel=Το NeoBandit εγκαταστάθηκε
es.FinishedHeadingLabel=NeoBandit está instalado
fi.FinishedHeadingLabel=NeoBandit on asennettu
fr.FinishedHeadingLabel=NeoBandit est installé
he.FinishedHeadingLabel=‏NeoBandit הותקן
hu.FinishedHeadingLabel=A NeoBandit telepítve
it.FinishedHeadingLabel=NeoBandit è installato
ja.FinishedHeadingLabel=NeoBandit をインストールしました
ko.FinishedHeadingLabel=NeoBandit 설치 완료
nb.FinishedHeadingLabel=NeoBandit er installert
nl.FinishedHeadingLabel=NeoBandit is geïnstalleerd
pl.FinishedHeadingLabel=Zainstalowano NeoBandit
ptbr.FinishedHeadingLabel=NeoBandit instalado
pt.FinishedHeadingLabel=NeoBandit instalado
ro.FinishedHeadingLabel=NeoBandit este instalat
ru.FinishedHeadingLabel=NeoBandit установлен
sr.FinishedHeadingLabel=NeoBandit је инсталиран
sv.FinishedHeadingLabel=NeoBandit är installerat
tr.FinishedHeadingLabel=NeoBandit yüklendi
uk.FinishedHeadingLabel=NeoBandit встановлено
vi.FinishedHeadingLabel=Đã cài đặt NeoBandit
zhs.FinishedHeadingLabel=NeoBandit 已安装
zht.FinishedHeadingLabel=NeoBandit 已安裝
