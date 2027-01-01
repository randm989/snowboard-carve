# The version that friends download

`Ride.bat` changes many times a day, and two different versions can't ride together. So friends have a version of their own, renewed when Josh says so, and whoever hosts plays that one too.

| File | What it does |
|---|---|
| `release.ps1` | Packages the game, cleans it up, builds the installer, uploads it, and deletes all but the newest two |
| `Heelside.iss` | The installer, which is the updater too. It removes the files that the old version listed, so saves, ride logs and players' own levels stay |
| `downloads/` | What answers at download.joshrutz.com: hands out the installer and counts downloads. A Cloudflare Worker with R2 and D1, within the free plan |

- **Once:** `doppler run -- powershell -File Release\release.ps1 -Setup` makes the storage, the address and the counter. The API token needs the template "Edit Cloudflare Workers" plus "D1: Edit".
- **For each version:** raise `Together::version`, commit, then `doppler run -- powershell -File Release\release.ps1`. With `-NoUpload` it only makes the installer, in `Saved\Release`. Start that one and ride a little before it goes online.
- **Where to run it:** a clean copy of the version, with the private art in `BoardSim/data/private` and `Content`. The signpost and levels that aren't in the repository are left out by the script.
- **Where saves are:** this is a Shipping build, so they lie in `%LOCALAPPDATA%\SnowboardCarve\Saved`, away from the game. Players' own levels lie in the game's folder.
- **The link for a page:** `https://download.joshrutz.com/heelside?from=<site>`, where `<site>` is where the visitor came from, such as `reddit.com`. It always leads to the newest version.
- **In the game:** a packaged one reads `latest.json` once at the start (`core/Update.h`, `GameUpdate.cpp`). If a newer version is out, the title screen offers it, fetches it, closes the game and runs the installer, which starts the game again.
- **Numbers:** started and finished downloads by day, country and source, with updates apart from new downloads. Totals only, and nothing about single visitors. `-Setup` leaves a link to them in `Saved\Release`.

`.github/installer-check.ps1` goes through install, update and uninstall with a pretend game on a Windows machine, whenever something here changes.
