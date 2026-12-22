# Give every Switch game a tile

After [one game works with Lichii](switch.md), use the offline helper to prepare one Sunshine application per game. WarpU groups applications whose names begin with the exact prefix `Switch - `. A single Wii U host profile can use all of them. Each launches its own game with the same Handheld profile and controller mapping.

## Prepare a private working folder

1. On the Windows host, save your game, close Lichii, end the Sunshine session and stop Sunshine. Locate the active `apps.json` in the same configuration folder as `sunshine.conf`. In a standard Windows installation, check `%ProgramFiles%\Sunshine\config`.
2. Make a separate private backup of the entire configuration folder. Keep it outside the kit and away from synced folders. Application commands and environment variables may contain private information.
3. Open PowerShell as your normal user in the extracted server kit root or the SD package's **Desktop** folder. With the standalone guide, create a folder named `tools` in your private working directory and save [lichii_apps.py](../tools/lichii_apps.py) there. The folder should contain `tools\lichii_apps.py`. Use Python 3.8 or later. No extra packages are required.
4. Choose trusted, local game files you have already tested in Lichii. Use a short title for each. Ensure the Windows account that runs the games can read the executable, configuration and game files.

Adjust these variables. Use a private, writable folder on a local drive for the new review file. The examples below assume the current folder meets those conditions.

```powershell
$exe = 'C:\Games\Lichii\eden-cli.exe'
$cfg = Join-Path $env:LOCALAPPDATA 'LichiiGamepad\warpu.ini'
$apps = Join-Path $env:ProgramFiles 'Sunshine\config\apps.json'
Get-Item -LiteralPath $exe, $cfg, $apps -ErrorAction Stop
```

## Generate one review file

For the first run, choose the individual games explicitly. The first entry below appears as **Switch - Star Trail**. The second uses the file name **Switch - Puzzle Garden**. PowerShell's argument array keeps paths with spaces intact.

```powershell
$choices = @(
    '--exe', $exe, '--config', $cfg,
    '--named-game', 'Star Trail', 'D:\Games\Star Trail\game.nro',
    '--game', 'D:\Games\Puzzle Garden.nro',
    '--merge', $apps, '--out', '.\apps-review.json'
)
py -3 .\tools\lichii_apps.py @choices
if ($LASTEXITCODE -eq 0) { notepad.exe .\apps-review.json }
```

Alternatively use one curated directory containing only launchable base games. The helper looks at the immediate children of the directory, accepts `.nro`, `.xci` and `.nsp` names regardless of case, and sorts the additions by title. It does not open the games or distinguish updates and DLC. Keep those out of the selected directory.

```powershell
py -3 .\tools\lichii_apps.py --exe $exe --config $cfg --directory 'D:\Switch\Playable' --merge $apps --out '.\apps-library-review.json'
```

- Repeat `--game`, `--named-game` or `--directory` as needed. Supply absolute drive-letter paths for the games, executable and INI. Give `--named-game` the title without the prefix. Keep the prefix and title within 255 UTF-8 bytes in total. Avoid double quotes, dollar and percent signs in titles.
- With `--merge`, the helper reads the existing UTF-8 JSON, keeps the original applications, environment and other fields, and appends the new entries. It creates a new file without changing Sunshine. Without `--merge`, the file contains only additions and an empty environment. **Never install an additions-only file over an existing list.**
- For a later import, select only new games. Duplicate names, including case differences, stop the import. Use `--named-game` to distinguish two files named `game.nro`. Choose a fresh output filename on every run.
- Use ordinary folders on a fixed or removable local drive. Network shares, links, junctions, device names, parent directory components and filenames containing double quotes or characters such as `%`, `$`, `^`, `&` and `!` are rejected. Move or rename the affected file before generating entries. Changing the display title alone cannot fix an unsafe launch path.

## Install, test and roll back

1. Inspect the new file locally. Check Desktop and every previous app are still present. Verify each new title, full command, working directory and `elevated = false`. Do not upload this file or paste its contents into an issue.
2. With Sunshine stopped and the original backup secure, install the **reviewed merged** file as the active `apps.json`. If you only want a few entries, use Sunshine's Applications editor instead. Follow the [manual instructions](switch.md) for the unescaped command syntax.
3. Start Sunshine. Check the Applications list on the PC. Reopen the Switch library in WarpU to refresh it. Launch one game, verify both sticks and a corner tap, save and exit the game, then try the second tile. Disconnecting alone can leave a session running.
4. To roll back, stop Sunshine, restore the original `apps.json`, restart Sunshine and verify Desktop. Remove unneeded review files privately. The helper never starts a game, edits pairing records or restarts services.

The automated tests use temporary files with a simulated Windows drive mapping. A live launch still needs the target Windows PC, Sunshine, Lichii and the Wii U.
