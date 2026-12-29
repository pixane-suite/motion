; Pixane Motion — © 2026 Georges Christophe (chrypox).
; Installateur de Pixane Motion (Inno Setup 7, gratuit : https://jrsoftware.org/isdl.php), même présentation que
; celui de Pixane Photo (D:\retouche-ia\installateur\Pixane.iss).
; Compilé par construire-installateur.cmd, qui prépare d'abord les fichiers dans publication\Pixane Motion
; (installateur\preparer.py) et donne la version (lue dans CMakeLists.txt).
; Une nouvelle version = un nouveau Pixane-Motion-Setup-x.y.z-64bits.exe : lancé sur un PC où Pixane Motion est déjà
; installé, il le met à jour (même AppId ci-dessous, à NE JAMAIS changer). Réglages (registre) et dossiers de travail
; ne sont pas touchés.
; Pages : langue, accueil, licence, dossier, options (icône, fichiers .pixmot, taille de l'interface), installation.
; Rien n'est téléchargé : tout est dans l'installateur.
; Désinstallation : propose de supprimer aussi les réglages et le dossier de travail (non par défaut) ; les projets
; et les exportations ne sont jamais touchés.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

; ESSAIS SUR LE PC DE CHRISTOPHE : compiler avec /DEssai (identifiant, nom, raccourcis et clé de registre à part),
; comme pour Pixane Photo : un essai fait avec le vrai AppId puis désinstallé effacerait l'inscription de la vraie
; installation. Un essai n'associe jamais les .pixmot.
[Setup]
#ifdef Essai
#define NomRaccourci "Pixane Motion essai"
AppId={{975019F3-8238-41BE-A11F-36821B8ACF79}
#define CleDesinst "Software\Microsoft\Windows\CurrentVersion\Uninstall\{975019F3-8238-41BE-A11F-36821B8ACF79}_is1"
AppName=Pixane Motion essai
#define CleReglages "Software\Pixane\Pixane Motion-essais"
#else
#define NomRaccourci "Pixane Motion"
AppId={{57F875AF-6D54-48FD-A923-E1A15FA8F71D}
#define CleDesinst "Software\Microsoft\Windows\CurrentVersion\Uninstall\{57F875AF-6D54-48FD-A923-E1A15FA8F71D}_is1"
AppName=Pixane Motion
#define CleReglages "Software\Pixane\Pixane Motion"
#endif
AppVersion={#AppVersion}
AppVerName=Pixane Motion {#AppVersion}
AppPublisher=chrypox
AppCopyright=© 2026 Georges Christophe (chrypox)
ShowLanguageDialog=yes
VersionInfoVersion={#AppVersion}
VersionInfoDescription=Installation de Pixane Motion
; Program Files\Pixane\Pixane Motion (le dossier Pixane réunit la Suite Pixane) ; une mise à jour garde le dossier choisi
#ifdef Essai
DefaultDirName={autopf}\Pixane\Pixane Motion essai
DefaultGroupName=Pixane essai
#else
DefaultDirName={autopf}\Pixane\Pixane Motion
DefaultGroupName=Pixane
#endif
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
DisableDirPage=no
OutputDir=..\publication\installateur
#ifdef Essai
OutputBaseFilename=Pixane-Motion-Setup-{#AppVersion}-64bits-ESSAI
UninstallDisplayName=Pixane Motion essai
#else
OutputBaseFilename=Pixane-Motion-Setup-{#AppVersion}-64bits
UninstallDisplayName=Pixane Motion
#endif
SetupIconFile=..\ressources\pixane-motion.ico
UninstallDisplayIcon={app}\pixane-motion.ico
WizardStyle=modern
; Présentation : bande bleu nuit à gauche des pages d'accueil et de fin (logo, nom, petite capture), bandeau bleu nuit
; en haut des autres pages (voir [Code]). Images fabriquées par images\fabrique_images.py, une par réglage d'affichage
; (100 % à 250 %) ; Setup prend la mieux adaptée. Capture anglaise chargée dans [Code].
DisableWelcomePage=no
WizardImageFile=images\accueil-fr-202x386.png,images\accueil-fr-269x515.png,images\accueil-fr-336x643.png,images\accueil-fr-403x772.png,images\accueil-fr-430x824.png,images\accueil-fr-534x1022.png
WizardSmallImageFile=images\logo-58.png,images\logo-77.png,images\logo-97.png,images\logo-116.png,images\logo-124.png,images\logo-143.png,images\logo-159.png
Compression=lzma2/max
; journal de l'installation dans %TEMP% (Setup Log …txt), repris par Aide > Préparer un rapport pour l'auteur
SetupLogging=yes
SolidCompression=yes
SetupArchitecture=x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; Par défaut pour l'utilisateur seulement (sans droits administrateur), avec le choix « pour tous les utilisateurs ».
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
UsedUserAreasWarning=no
; jamais « force » : un projet pas enregistré serait perdu (pixane-mcp.exe est arrêté par PrepareToInstall)
CloseApplications=yes
RestartApplications=no
ChangesAssociations=yes

[Languages]
; Page de licence (Licence Pixane 1.3) : le texte français fait foi, l'anglais est une traduction de courtoisie.
Name: "french"; MessagesFile: "compiler:Languages\French.isl"; LicenseFile: "..\LICENSE"
Name: "english"; MessagesFile: "compiler:Default.isl"; LicenseFile: "..\LICENSE.en.txt"

[CustomMessages]
french.DossierProtege=Windows n'autorise pas Pixane Motion à écrire dans « %1 » : c'est un dossier protégé (comme Program Files), et l'installation se fait « pour moi seulement », sans droits administrateur.%n%nChoisissez un autre dossier, par exemple :%n%2%n%nou relancez l'installateur et choisissez « Installer pour tous les utilisateurs ».
french.CreerIcone=Créer une icône sur le Bureau
french.Associer=Ouvrir les projets (.pixmot) avec Pixane Motion
french.TailleInterface=Taille de l'interface (modifiable ensuite dans Édition > Préférences ; ce choix ne remplace pas celui déjà fait dans Pixane Motion) :
french.Taille100=Normale (100 %)
french.Taille85=Compacte (85 %, pour les petits écrans)
french.Taille125=Grande (125 %)
french.Taille150=Très grande (150 %, pour les écrans 4K)
french.TypeProjet=Projet Pixane Motion
french.DesinstReglages=Supprimer aussi les réglages de Pixane Motion (langue, dossiers choisis, projets récents…), son dossier de travail et ses sauvegardes automatiques ?%n%nTes projets et tes exportations ne sont pas touchés.%n%nNon : les réglages resserviront si tu réinstalles Pixane Motion.
french.AssistantIA=Brancher Pixane Motion aux assistants IA installés sur ce PC (Claude Code, Claude Desktop, Codex, Gemini CLI, LM Studio) : on peut alors lui demander une animation en quelques mots. Rien n'est téléchargé ; sans assistant installé, rien ne se passe.
french.GroupeIA=Assistant IA (réglable ensuite dans Édition > Préférences > Intelligence artificielle) :
french.ModelesIA=Télécharger les modèles pour détourer ou enlever un élément d'une vidéo (PP-OCRv4, LaMa et SAM 2.1, 378 Mo, licence Apache 2.0)
french.GroupeModeles=Intelligence artificielle (modifiable ensuite dans Édition > Préférences ; déjà là si Pixane Video les a) :
french.EchecModele=Un modèle d'intelligence artificielle n'a pas pu être téléchargé :%n%1%n%nL'installation continue ; il pourra être téléchargé plus tard dans Édition > Préférences.
french.BranchementAssistants=Branchement aux assistants IA…
english.DossierProtege=Windows does not allow Pixane Motion to write to "%1": it is a protected folder (like Program Files), and the installation is "for me only", without administrator rights.%n%nChoose another folder, for example:%n%2%n%nor run the installer again and choose "Install for all users".
english.CreerIcone=Create a desktop icon
english.Associer=Open projects (.pixmot) with Pixane Motion
english.TailleInterface=Interface size (can be changed later in Edit > Preferences; this choice does not replace one already made in Pixane Motion):
english.Taille100=Normal (100 %)
english.Taille85=Compact (85 %, for small screens)
english.Taille125=Large (125 %)
english.Taille150=Very large (150 %, for 4K screens)
english.TypeProjet=Pixane Motion project
english.DesinstReglages=Also delete Pixane Motion's settings (language, chosen folders, recent projects…), its work folder and its automatic backups?%n%nYour projects and exports are not touched.%n%nNo: the settings will be reused if you reinstall Pixane Motion.
english.AssistantIA=Connect Pixane Motion to the AI assistants installed on this PC (Claude Code, Claude Desktop, Codex, Gemini CLI, LM Studio): you can then ask it for an animation in a few words. Nothing is downloaded; with no assistant installed, nothing happens.
english.GroupeIA=AI assistant (can be changed later in Edit > Preferences > Artificial intelligence):
english.ModelesIA=Download the models to cut out or remove an object from a video (PP-OCRv4, LaMa and SAM 2.1, 378 MB, Apache 2.0 licence)
english.GroupeModeles=Artificial intelligence (can be changed later in Edit > Preferences; already there if Pixane Video has them):
english.EchecModele=An artificial intelligence model could not be downloaded:%n%1%n%nInstallation continues; it can be downloaded later in Edit > Preferences.
english.BranchementAssistants=Connecting to AI assistants…

[Tasks]
Name: "desktopicon"; Description: "{cm:CreerIcone}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
#ifndef Essai
Name: "associer"; Description: "{cm:Associer}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "assistantia"; Description: "{cm:AssistantIA}"; GroupDescription: "{cm:GroupeIA}"
#endif
Name: "modelesia"; Description: "{cm:ModelesIA}"; GroupDescription: "{cm:GroupeModeles}"; Flags: unchecked
Name: "taille100"; Description: "{cm:Taille100}"; GroupDescription: "{cm:TailleInterface}"; Flags: exclusive
Name: "taille85"; Description: "{cm:Taille85}"; GroupDescription: "{cm:TailleInterface}"; Flags: exclusive unchecked
Name: "taille125"; Description: "{cm:Taille125}"; GroupDescription: "{cm:TailleInterface}"; Flags: exclusive unchecked
Name: "taille150"; Description: "{cm:Taille150}"; GroupDescription: "{cm:TailleInterface}"; Flags: exclusive unchecked

[InstallDelete]
; Mise à jour : les bibliothèques de l'ancienne version sont retirées avant de copier la nouvelle (les noms des DLL
; changent d'une version de FFmpeg ou de Qt à l'autre : aucune ne doit rester).
Type: files; Name: "{app}\*.dll"
Type: filesandordirs; Name: "{app}\generic"
Type: filesandordirs; Name: "{app}\iconengines"
Type: filesandordirs; Name: "{app}\imageformats"
Type: filesandordirs; Name: "{app}\multimedia"
Type: filesandordirs; Name: "{app}\networkinformation"
Type: filesandordirs; Name: "{app}\platforms"
Type: filesandordirs; Name: "{app}\styles"
Type: filesandordirs; Name: "{app}\tls"
Type: filesandordirs; Name: "{app}\translations"
Type: filesandordirs; Name: "{app}\licences"
Type: filesandordirs; Name: "{app}\docs"

[Files]
; Seulement le programme et ses bibliothèques (préparés par preparer.py) : aucun réglage, projet ni vidéo.
Source: "..\publication\Pixane Motion\*"; DestDir: "{app}"; Excludes: "*.pixmot,*.log,*.pdb,*.ilk"; Flags: ignoreversion recursesubdirs createallsubdirs
; Images de l'accueil en anglais : seulement pour l'installateur, jamais copiées sur le PC.
Source: "images\accueil-en-*.png"; Flags: dontcopy

[Registry]
; Langue choisie dans l'installateur = langue de Pixane Motion (modifiable ensuite dans Édition > Préférences).
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "langue"; ValueData: "fr"; Languages: french; Check: not MiseAJour
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "langue"; ValueData: "en"; Languages: english; Check: not MiseAJour
; Option « Taille de l'interface » : seulement si Pixane Motion n'en a pas déjà une (choisie dans les Préférences).
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "echelle_interface"; ValueData: "100"; Flags: createvalueifdoesntexist; Tasks: taille100
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "echelle_interface"; ValueData: "85"; Flags: createvalueifdoesntexist; Tasks: taille85
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "echelle_interface"; ValueData: "125"; Flags: createvalueifdoesntexist; Tasks: taille125
Root: HKCU; Subkey: "{#CleReglages}"; ValueType: string; ValueName: "echelle_interface"; ValueData: "150"; Flags: createvalueifdoesntexist; Tasks: taille150
; Fichiers .pixmot ouverts par Pixane Motion (seulement si la case est cochée ; jamais par un essai). Identifiant à
; part, « Pixane.Motion.Projet » : Pixane Photo utilise « Pixane.Projet », Pixane Video « Pixane.Video.Projet » : aucun ne gêne l'autre.
#ifndef Essai
Root: HKA; Subkey: "Software\Classes\.pixmot"; ValueType: string; ValueName: ""; ValueData: "Pixane.Motion.Projet"; Flags: uninsdeletevalue; Tasks: associer
Root: HKA; Subkey: "Software\Classes\Pixane.Motion.Projet"; ValueType: string; ValueName: ""; ValueData: "{cm:TypeProjet}"; Flags: uninsdeletekey; Tasks: associer
Root: HKA; Subkey: "Software\Classes\Pixane.Motion.Projet\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\pixane-motion.ico"; Tasks: associer
Root: HKA; Subkey: "Software\Classes\Pixane.Motion.Projet\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\Pixane Motion.exe"" ""%1"""; Tasks: associer
#endif

[Icons]
Name: "{autoprograms}\{#NomRaccourci}"; Filename: "{app}\Pixane Motion.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\{#NomRaccourci}"; Filename: "{app}\Pixane Motion.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
; Case « Brancher aux assistants IA » : Pixane Motion s'inscrit lui-même (sans fenêtre).
#ifndef Essai
Filename: "{app}\Pixane Motion.exe"; Parameters: "/brancher-assistants"; WorkingDir: "{app}"; StatusMsg: "{cm:BranchementAssistants}"; Tasks: assistantia; Check: not MiseAJour; Flags: runhidden waituntilterminated runasoriginaluser
#endif
Filename: "{app}\Pixane Motion.exe"; WorkingDir: "{app}"; Description: "{cm:LaunchProgram,Pixane Motion}"; Flags: nowait postinstall skipifsilent runasoriginaluser
; Mise à jour lancée par Pixane Motion (« Télécharger et installer », /MISEAJOUR, sans questions) : il se rouvre.
Filename: "{app}\Pixane Motion.exe"; WorkingDir: "{app}"; Check: MiseAJour; Flags: nowait runasoriginaluser

[Code]
const
  NombreModeles = 6;
  { Couleurs au format Inno Setup ($BBGGRR). }
  BannerColor = $33241D;      { bleu nuit de la Suite Pixane, RGB 29, 36, 51 }
  BannerLineColor = $2A6AF0;  { orange du logo de Pixane Motion, RGB 240, 106, 42 }
  BannerTextColor = $D2E6F5;  { crème clair, RGB 245, 230, 210 }

var
  SupprimerReglages: Boolean;
  PageTelechargement: TDownloadWizardPage;
  ModeleTelecharge: array[0..5] of Boolean;

{ /MISEAJOUR : mise à jour lancée par Pixane Motion lui-même (Aide > Rechercher une mise à jour > Télécharger et
  installer), sans questions (/SILENT). La langue choisie depuis n'est pas remise, aucun modèle n'est téléchargé, et
  Pixane Motion se rouvre à la fin. }
function MiseAJour: Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/MISEAJOUR') = 0 then
      Result := True;
end;

{ ---------------------------------------------------------------- présentation (comme Pixane Photo) }
procedure StyleBanner(Panel: TPanel; Bevel: TBevel; Logo: TBitmapImage; Title, Description: TNewStaticText);
var
  Name: TNewStaticText;
  Line: TPanel;
  Margin, TextLeft, LineHeight: Integer;
begin
  Margin := ScaleX(16);
  LineHeight := ScaleY(3);
  Panel.ParentBackground := False;
  Panel.Color := BannerColor;
  Bevel.Visible := False;

  Line := TPanel.Create(Panel);
  Line.Parent := Panel;
  Line.BevelOuter := bvNone;
  Line.ParentBackground := False;
  Line.Color := BannerLineColor;
  Line.Height := LineHeight;
  Line.Align := alBottom;

  Logo.BackColor := BannerColor;
  Logo.Left := Margin;
  Logo.Top := (Panel.Height - LineHeight - Logo.Height) div 2;

  Name := TNewStaticText.Create(Panel);
  Name.Parent := Panel;
  Name.Caption := 'Pixane Motion';
  Name.AutoSize := True;
  Name.Font.Style := [fsBold];
  Name.Font.Size := 13;
  Name.Font.Color := BannerLineColor;
  Name.Color := BannerColor;
  Name.Left := Panel.Width - Name.Width - Margin - ScaleX(4);
  Name.Top := (Panel.Height - LineHeight - Name.Height) div 2;
  Name.Anchors := [akTop, akRight];

  TextLeft := Logo.Left + Logo.Width + ScaleX(14);
  Title.Left := TextLeft;
  Title.Width := Name.Left - TextLeft - Margin;
  Title.Color := BannerColor;
  Title.Font.Color := clWhite;
  Description.Left := TextLeft;
  Description.Width := Name.Left - TextLeft - Margin;
  Description.Color := BannerColor;
  Description.Font.Color := BannerTextColor;
end;

procedure LoadEnglishWelcomeImage;
var
  Sizes: TArrayOfString;
  I, Width: Integer;
  FileName: String;
begin
  Sizes := ['202x386', '269x515', '336x643', '403x772', '430x824', '534x1022'];
  FileName := Sizes[GetArrayLength(Sizes) - 1];
  for I := 0 to GetArrayLength(Sizes) - 1 do
  begin
    Width := StrToInt(Copy(Sizes[I], 1, Pos('x', Sizes[I]) - 1));
    if Width >= WizardForm.WizardBitmapImage.Width then
    begin
      FileName := Sizes[I];
      Break;
    end;
  end;
  FileName := 'accueil-en-' + FileName + '.png';
  ExtractTemporaryFile(FileName);
  WizardForm.WizardBitmapImage.PngImage.LoadFromFile(ExpandConstant('{tmp}\' + FileName));
  WizardForm.WizardBitmapImage2.PngImage.LoadFromFile(ExpandConstant('{tmp}\' + FileName));
end;

{ ---------------------------------------------------------------- dossier inscriptible ?
  Sans droits administrateur, Windows refuse d'écrire dans un dossier protégé (C:\Program Files, mais aussi
  D:\Program Files, la racine d'un disque…). On essaie d'écrire un petit fichier dans le dossier choisi, ou dans le
  plus proche dossier qui existe déjà (même vérification que Pixane Photo). }
function DossierInscriptible(Dossier: String): Boolean;
var
  Essai: String;
begin
  Dossier := RemoveBackslashUnlessRoot(Dossier);
  while not DirExists(Dossier) do
  begin
    if Length(ExtractFilePath(Dossier)) >= Length(Dossier) then Break;
    Dossier := RemoveBackslashUnlessRoot(ExtractFilePath(Dossier));
  end;
  Essai := AddBackslash(Dossier) + 'pixane-essai-ecriture.tmp';
  Result := SaveStringToFile(Essai, 'essai', False);
  if Result then DeleteFile(Essai);
end;

{ Modèles de « Détourer » et « Enlever un élément », dossier commun de la Suite (mêmes fichiers que Pixane Video). }
procedure InfosModele(I: Integer; var Url, Nom, Empreinte: String; var Taille: Int64);
var
  Sam: String;
begin
  Sam := 'https://huggingface.co/jax-image-tools/sam21-tiny-video-onnx/resolve/3cb090d9d0b4c897281fdcac7765c0f3a888c49f/';
  case I of
    0: begin
      Url := 'https://huggingface.co/SWHL/RapidOCR/resolve/main/PP-OCRv4/ch_PP-OCRv4_det_infer.onnx';
      Nom := 'pp-ocrv4-det.onnx';
      Empreinte := 'd2a7720d45a54257208b1e13e36a8479894cb74155a5efe29462512d42f49da9';
      Taille := 4745517;
    end;
    1: begin
      Url := 'https://github.com/pixane-suite/video/releases/download/modeles-ia/lama-pixane.onnx';
      Nom := 'lama-pixane.onnx';
      Empreinte := '7a89f9a4dccccc56ea7facb06416a4b51609f853cc4f5e1d8ffa14649e545098';
      Taille := 208153167;
    end;
    2: begin
      Url := Sam + 'vision_encoder.onnx';
      Nom := 'suivi-vision.onnx';
      Empreinte := '98311f41182f40c57cac2522180fff34b53931ce981412ddd8643ec27fb830e3';
      Taille := 109497134;
    end;
    3: begin
      Url := Sam + 'memory_attention.onnx';
      Nom := 'suivi-attention.onnx';
      Empreinte := 'afd5045a8fe48628d4da49a82b77351a43f7554f1f101a5052ab74aae69e3737';
      Taille := 32364264;
    end;
    4: begin
      Url := Sam + 'mask_decoder.onnx';
      Nom := 'suivi-decodeur.onnx';
      Empreinte := '6e75023b52586314ab1dcf5a49fb9731a983ffe2b7b2a419bd42cd2b2e77effa';
      Taille := 17800545;
    end;
  else
    begin
      Url := Sam + 'memory_encoder.onnx';
      Nom := 'suivi-memoire.onnx';
      Empreinte := '3a97e8ba25180b39e938ab52a0c4d085007b25f3e919f5672d4ecbcdd2ab9ee3';
      Taille := 5586836;
    end;
  end;
end;

function CheminModele(Nom: String): String;
begin
  Result := ExpandConstant('{localappdata}\Pixane\modeles\') + Nom;
end;

function ModeleDejaLa(Nom: String; Attendue: Int64): Boolean;
var
  Taille: Int64;
begin
  Result := FileSize64(CheminModele(Nom), Taille) and (Taille = Attendue);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  I: Integer;
  Url, Nom, Empreinte: String;
  Taille: Int64;
begin
  Result := True;
  { cases des modèles d'IA cochées : téléchargement juste avant l'installation (empreinte vérifiée) ; un échec
    n'arrête pas l'installation (boutons dans les Préférences) }
  if CurPageID = wpReady then
    for I := 0 to NombreModeles - 1 do
    begin
      InfosModele(I, Url, Nom, Empreinte, Taille);
      if WizardIsTaskSelected('modelesia') and not MiseAJour and not ModeleDejaLa(Nom, Taille) then
      begin
        PageTelechargement.Clear;
        PageTelechargement.Add(Url, Nom, Empreinte);
        PageTelechargement.Show;
        try
          try
            PageTelechargement.Download;
            ModeleTelecharge[I] := True;
          except
            if not PageTelechargement.AbortedByUser then
              MsgBox(FmtMessage(CustomMessage('EchecModele'), [GetExceptionMessage]), mbError, MB_OK);
          end;
        finally
          PageTelechargement.Hide;
        end;
      end;
    end;
  if (CurPageID = wpSelectDir) and not IsAdminInstallMode and not DossierInscriptible(WizardDirValue) then
  begin
    MsgBox(FmtMessage(CustomMessage('DossierProtege'), [WizardDirValue,
      ExpandConstant('{autopf}\Pixane\Pixane Motion')]), mbError, MB_OK);
    Result := False;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  I: Integer;
  Url, Nom, Empreinte: String;
  Taille: Int64;
begin
  if CurStep = ssPostInstall then
    for I := 0 to NombreModeles - 1 do
      if ModeleTelecharge[I] then
      begin
        InfosModele(I, Url, Nom, Empreinte, Taille);
        ForceDirectories(ExtractFilePath(CheminModele(Nom)));
        if not CopyFile(ExpandConstant('{tmp}\') + Nom, CheminModele(Nom), False) then
          MsgBox(FmtMessage(CustomMessage('EchecModele'), [CheminModele(Nom)]), mbError, MB_OK);
      end;
end;

procedure InitializeWizard;
begin
  PageTelechargement := CreateDownloadPage(SetupMessage(msgWizardPreparing), SetupMessage(msgPreparingDesc), nil);
  StyleBanner(WizardForm.MainPanel, WizardForm.Bevel1, WizardForm.WizardSmallBitmapImage,
    WizardForm.PageNameLabel, WizardForm.PageDescriptionLabel);
  if ActiveLanguage = 'english' then
    LoadEnglishWelcomeImage;
end;

{ Relais de l'assistant IA (pixane-mcp.exe, lancé par Claude Code ou Claude Desktop) : il garde son fichier ouvert et
  bloquait la mise à jour. Arrêté avant l'installation (seulement ceux de ce dossier) ; l'assistant le relance. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Code: Integer;
  Dossier: String;
begin
  Result := '';
  Dossier := ExpandConstant('{app}');
  StringChangeEx(Dossier, '''', '''''', True);
  Exec(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'),
       '-NoProfile -NonInteractive -ExecutionPolicy Bypass -Command "Get-Process pixane-mcp -ErrorAction SilentlyContinue | ' +
       'Where-Object { $_.Path -like ''' + Dossier + '\*'' } | Stop-Process -Force"',
       '', SW_HIDE, ewWaitUntilTerminated, Code);
  Log('Relais de l''assistant IA arrêtés (code ' + IntToStr(Code) + ')');
end;

{ ---------------------------------------------------------------- désinstallation
  Propose (réponse « Non » par défaut) de supprimer les réglages (HKCU\Software\Pixane\Pixane Motion seulement : les
  autres logiciels de la Suite Pixane gardent les leurs) et les dossiers de travail et de sauvegarde automatique
  (%LOCALAPPDATA%\Pixane\Pixane Motion). Les projets (.pixmot) et les exportations ne sont jamais touchés. }
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Donnees, Travail: String;
begin
  if (CurUninstallStep = usUninstall) and not UninstallSilent then
    SupprimerReglages := MsgBox(CustomMessage('DesinstReglages'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
  if (CurUninstallStep = usPostUninstall) and SupprimerReglages then
  begin
    { dossier de travail choisi dans les Préférences (s'il a été changé), lu avant d'effacer les réglages }
    if RegQueryStringValue(HKCU, '{#CleReglages}\dossiers', 'travail', Travail) and (Travail <> '') then
    begin
      StringChangeEx(Travail, '/', '\', True);
      DelTree(AddBackslash(Travail) + 'exports', True, True, True);
      RemoveDir(Travail);                   { seulement s'il est vide }
    end;
    RegDeleteKeyIncludingSubkeys(HKCU, '{#CleReglages}');
    RegDeleteKeyIfEmpty(HKCU, 'Software\Pixane');
#ifndef Essai
    Donnees := ExpandConstant('{localappdata}\Pixane\Pixane Motion');
    DelTree(Donnees, True, True, True);
    RemoveDir(ExpandConstant('{localappdata}\Pixane'));   { seulement s'il est vide (autres logiciels de la Suite…) }
#endif
  end;
end;

procedure InitializeUninstallProgressForm;
begin
  StyleBanner(UninstallProgressForm.MainPanel, UninstallProgressForm.Bevel1, UninstallProgressForm.WizardSmallBitmapImage,
    UninstallProgressForm.PageNameLabel, UninstallProgressForm.PageDescriptionLabel);
end;
