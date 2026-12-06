# Willow City

Unreal-Engine-5.8-Projekt (C++ und Blueprints). Versionsverwaltung mit Git und Git LFS.

## Voraussetzungen

| Was | Version / Hinweis |
|---|---|
| Unreal Engine | **5.8** (installiert z. B. unter `D:\UE\UE_5.8`) |
| Visual Studio | 2022 oder neuer, Workload "Desktop-Entwicklung mit C++" |
| Git | aktuell |
| Git LFS | aktuell (`git lfs install` einmal ausführen) |

## Projekt holen

```powershell
git clone https://github.com/VerToxXDWA/Test-2.git
cd Test-2
git lfs pull
```

`git lfs pull` ist wichtig. Ohne diesen Schritt sind die Assets (`.uasset`, `.umap`, Texturen) nur kleine Platzhalterdateien, und das Projekt lässt sich nicht öffnen.

## Projekt bauen und starten

1. `Willow_City.uproject` per Doppelklick öffnen. Wenn Unreal nach dem Bauen der Module fragt, mit **Ja** bestätigen.
2. Oder über die Kommandozeile den Editor bauen:
   ```powershell
   & "D:\UE\UE_5.8\Engine\Build\BatchFiles\Build.bat" Willow_CityEditor Win64 Development "-Project=D:\Pfad\zu\Test-2\Willow_City.uproject" -WaitMutex -NoHotReload
   ```
   Pfad und Engine-Ordner an deinen Rechner anpassen.
3. Das Spiel selbst (ohne Editor) bauen:
   ```powershell
   & "D:\UE\UE_5.8\Engine\Build\BatchFiles\Build.bat" Willow_City Win64 Development "-Project=D:\Pfad\zu\Test-2\Willow_City.uproject" -WaitMutex -NoHotReload
   ```

Beim ersten Öffnen erzeugt Unreal Shader und Zwischendaten. Das dauert einige Minuten und ist normal.

## Packaging (spielbare Version)

```powershell
& "D:\UE\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=D:\Pfad\zu\Test-2\Willow_City.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=D:\Willow_City_Packaged" -utf8output -unattended
```

Dauert etwa 20 Minuten. Das Ergebnis liegt in `D:\Willow_City_Packaged`, gestartet wird `Willow_City.exe`.

## Ordnerstruktur

| Ordner / Datei | Inhalt | Im Git? |
|---|---|---|
| `Source/` | C++-Code | ja |
| `Content/` | Maps, Blueprints, Assets (LFS) | ja |
| `Config/` | Projekteinstellungen | ja |
| `Willow_City.uproject` | Projektdatei | ja |
| `Binaries/`, `Build/`, `Intermediate/`, `Saved/`, `DerivedDataCache/` | werden lokal erzeugt | nein |
| `scripts/`, `exports/`, `renders/` | Python-Skripte und Export-Material | ja |
| `*.blend`, `fuer claude/` | Blender-Quelldateien und Screenshots | nein (ausgeschlossen) |

## Mitarbeiten

- Vor dem Arbeiten `git pull` und `git lfs pull` ausführen.
- Maps und Blueprints nicht gleichzeitig mit anderen bearbeiten. Binärdateien lassen sich nicht zusammenführen, bei Konflikten geht eine Änderung verloren. Vorher absprechen, wer welche Map bearbeitet.
- Vor dem Committen prüfen: `git status`. Nur Projektdateien committen, keine Build-Ordner.
- Kleinere, häufige Commits sind besser als wenige große.

## Probleme

- **Assets fehlen oder sind nur wenige Bytes groß:** `git lfs pull` ausführen.
- **Fehler beim Bauen mit MSVC:** Die Target-Dateien in `Source/` setzen die Clang-Flags nur für Clang. Falls ein Fehler auftritt, den genauen Compilerausgang prüfen.
- **"Modules are missing"-Dialog:** mit **Ja** bestätigen, Unreal baut die Module neu.
