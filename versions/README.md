# Firmware versioning

> [!IMPORTANT]
> **Checklist for reviewers (human and bot).** A PR needs attention here when it:
>
> 1. **Changes `versions/pathfilters.json`** → the generated `versions/**/version.json` files must be updated in the same PR. Run `pwsh versions/Update-PathFilters.ps1 -Check`; it must report *up to date*.
> 2. **Adds, renames or removes** a target board, a platform/vendor folder under `targets/`, or a top-level folder that feeds the build → regenerate with `pwsh versions/Update-PathFilters.ps1` and commit the changed `version.json` files. Renamed or removed paths make the script fail until the spec is fixed.
> 3. **Changes how sources are assembled** (`CMake/**`, a target `CMakeLists.txt`, `FindXXX.cmake` modules, nanoBooter source lists) or **edits the spec** → run `pwsh versions/Test-BuildCoverage.ps1` on a build of an affected target (see [Coverage check](#coverage-check)) and mention the result in the PR.
> 4. **Edits a `version.json` by hand** → don't. Only the `version` field of the parent files (`versions/<image>/version.json`) is edited by hand; leaf files are generated.
>
> A missing path filter is a silent failure: changes to that file won't bump the version, so different binaries ship with the same version number.

## How it works

Each firmware image has its own version, per platform, computed by [Nerdbank.GitVersioning](https://github.com/dotnet/Nerdbank.GitVersioning) (nbgv):

| Version | What it versions | Where |
|---|---|---|
| `firmware/<platform>` | the build version (`BUILD_VERSION`) passed to CMake. Not used for packages anymore | `versions/firmware/<platform>/version.json` |
| `nanoCLR/<platform>` | the nanoCLR image, reported as the CLR version | `versions/nanoCLR/<platform>/version.json` |
| `nanoBooter/<platform>` | the nanoBooter image, reported as the booter version (platforms with a nanoBooter only) | `versions/nanoBooter/<platform>/version.json` |
| `nanoMCUboot/<platform>` | the nanoMCUboot bootloader, reported by the SMP device info command (platforms with MCUboot only) | `versions/nanoMCUboot/<platform>/version.json` |

Platforms are the RTOS folders, split by vendor where the tree already is: `ChibiOS`, `ESP32`, `FreeRTOS-NXP`, `TI_SimpleLink`, `ThreadX-<vendor>`.

Versions have the format `major.minor.patch.height`:

- `major.minor.patch` is set by hand in the parent file, e.g. `versions/nanoCLR/version.json`, and applies to all the platforms of that image. It always has 3 numbers: that's what makes nbgv put the height in the 4th field.
- `height` is the number of commits since `major.minor.patch` was last changed that touched a path matched by the leaf's `pathFilters`. A commit that touches only ESP32 code doesn't change any ChibiOS version; a booter-only change doesn't change the nanoCLR version.
- Packages are versioned by their image (see [Packages](#packages)), in the formats used before per-image versioning: `major.minor.patch.height` for stable and `major.minor.patch-preview.height` for preview.
- The versions started at `2.0.1`, so they sort above every `2.0.0.<build counter>` published before.
- nanoCLR and nanoBooter moved to `2.0.2` when packages switched to image versions. The old combined packages used the firmware version (e.g. `2.0.1-preview.85`), which is higher than any `2.0.1.x`; `2.0.2-preview.N` sorts above it. nanoMCUboot stays at `1.0.0`: its package name is new.

### Packages

Published to Cloudsmith (`net-nanoframework`), each one with the version of the image it holds, the same one the device reports:

| Package | Version | Files |
|---|---|---|
| `<Target>` | nanoCLR (`TargetInfo.ClrVersion`; for MCUboot also the signed image header) | nanoCLR, `native_assemblies.json`, and on targets with nanoBooter also nanoBooter and the combined DFU/BIN/UF2. ESP32 and TI SimpleLink: as before |
| `<Target>-nanoBooter` | nanoBooter (`TargetInfo.BooterVersion`), targets with nanoBooter | `nanoBooter.bin/.hex` (+ `.dfu`/`.uf2` if built) |
| `<Target>-nanoMCUboot` | nanoMCUboot, targets with MCUboot | `nanoMCUboot.bin/.hex/.dfu` |

- A package is uploaded only when that name and version isn't in the repo yet, and never with `--republish`. A bootloader-only commit uploads only the bootloader package; the combined files inside `<Target>` then hold an older booter than the latest booter package. `bootloader.version` in `native_assemblies.json` says which one.
- On targets with MCUboot (`bootloader.kind` = `nanoMCUboot`) the build signs nanoCLR (CMake, `nf_sign_nanoclr_image`) and there is no unsigned `nanoCLR.bin`/`nanoCLR.hex`: the CLR package has `nanoCLR.signed.bin` and `nanoCLR.signed.hex` instead (the hex is addressed to the primary slot). Tools should read `bootloader.kind` and, for packages published before this, fall back to `nanoCLR.bin`.
- `native_assemblies.json` has a `bootloader` object: `kind` (`nanoBooter`, `nanoMCUboot` or `none`), `version` (the booter built in the same run) and `minVersion` (oldest booter this nanoCLR works with, omitted when there's no known bound). Set `minVersion` with the CMake cache variable `NF_BOOTLOADER_MIN_VERSION`, only when a nanoCLR change needs a bootloader change.
- Stable (`main`) goes to `nanoframework-images`; `develop*`, `release*` and `ForceUpload` go to `nanoframework-images-dev` as `major.minor.patch-preview.height`. PR builds aren't published: images and the zips staged as pipeline artifacts use `0.0.<PR>.<height>`.
- Community targets keep the single legacy package.
- To keep a stable version from equalling a preview one, bump the patch of each image in `versions/<image>/version.json` on the release branch.

The leaves inherit the nbgv settings from the root `version.json`, which is still used for the WIN32, POSIX and netcore builds and for the release process.

> [!NOTE]
> The `version` in the root `version.json` does **not** set the firmware image versions: the leaves get their `major.minor.patch` from the parent files in `versions/`. The root `version` only applies to:
>
> - The builds that don't use `versionLeaf`: WIN32 and POSIX nanoCLR, and the nf-Community-Targets pipeline, as `major.minor.patch.<counter>`.
> - `nbgv prepare-release`, which names the release branch after it.
>
> Keep the root `version` equal to the one in `versions/firmware/version.json`, so the release branch name matches the firmware being released.
>
> Removing the root `version.json` requires moving those builds and the release process to leaves first. It also holds the nbgv settings the leaves inherit.

### Releases

The release process (`nbgv prepare-release`, run by the `StartReleaseCandidate` step in `azure-pipelines.yml`) only updates the root `version.json`. It doesn't touch the files in `versions/`:

- The heights keep increasing on their own, so every release gets new image versions whenever their sources changed.
- To start a new version for an image (e.g. nanoCLR `2.0.1` → `2.1.0`), edit the `version` in the parent file (`versions/firmware/version.json`, `versions/nanoCLR/version.json`, `versions/nanoBooter/version.json` or `versions/nanoMCUboot/version.json`) by hand, in its own commit. The height of that image restarts from 0 on all platforms.
- The package versions nanoff and Cloudsmith see are the image versions, so bumping an image version bumps its package.
- `versions/firmware/version.json` only feeds `BUILD_VERSION`. When bumping it, bump the root `version.json` to the same version in the same commit.
- Never lower a version: nanoff would see the new firmware as older than what's on the devices.

Versions are reproducible locally:

```powershell
nbgv get-version -p versions/nanoBooter/ChibiOS -v SimpleVersion
```

### In the build

- CMake receives `NANOCLR_VERSION` and `NANOBOOTER_VERSION`, both defaulting to `BUILD_VERSION` (so local builds and presets work unchanged).
- The generated `target_os.h` defines `NANOCLR_VERSION_*` and `NANOBOOTER_VERSION_*`, and maps `VERSION_*` to the image being built (`I_AM_NANOBOOTER`).
- On MCUboot targets:
  - `NANOMCUBOOT_VERSION` (also defaulting to `BUILD_VERSION`) is built into nanoMCUboot as `NF_NANOMCUBOOT_BUILD_VERSION`.
  - The nanoCLR image is signed with the **nanoCLR** version, as `major.minor.patch+height`: that's the image MCUboot validates and swaps. MCUboot compares the `+height` part because `MCUBOOT_VERSION_CMP_USE_BUILD_NUMBER` is set in `mcuboot_config.h`.
- In Azure Pipelines, `azure-pipelines-templates/nb-gitversioning.yml` computes the versions when the job passes `versionLeaf`, and sets `NANOCLR_PACKAGE_VERSION` and `NANOCLR_PREVIEW_PACKAGE_VERSION`, with the same pair for `NANOBOOTER_` and `NANOMCUBOOT_` when the platform has that leaf. Jobs without it (community targets, WIN32, POSIX) use the legacy root version plus build counter.
- The run's build number is set once in `Build_Pre_Checks` (`set-build-number.yml`); each job adds a build tag with its image versions.
- A platform leaf exists for an image even if some boards of the platform don't build it (e.g. an MCUboot board has no nanoBooter), so `pack-publish-artifacts.yml` creates a bootloader package only when the build produced `nanoBooter.bin` or `nanoMCUboot.bin`.

## Path filters

nbgv stable releases only support plain path prefixes in `pathFilters`. To keep them maintainable, the filters are generated:

- `versions/pathfilters.json` is the **source of truth**. Paths are repository-root relative, can use `*`, `?` and `**` wildcards, and `@name` references a named set. An exclude identical to an include is dropped, so a leaf can include its own platform files while excluding a set with all the platforms.
- `versions/Update-PathFilters.ps1` expands the spec against the files tracked by git and writes each leaf `version.json`.

Guidelines when editing the spec:

- **Over-including is safe**: it only causes extra version bumps.
- **Under-including is not**: a change wouldn't bump the version. When in doubt, include.
- Keep the booter's `src` list (`src-booter`) and the `clr-only` exclusions in sync with what the booter actually compiles; the coverage check tells you.
- The booter only tracks the Kconfig files listed in `kconfig-booter`. `Kconfig.apis`, `Kconfig.graphics` and `Kconfig.networking` are left out because no booter source uses their symbols. When adding a `Kconfig.*` file, or when booter code starts using a symbol from one of the excluded files, update `kconfig-booter`. The coverage check can't detect this, because Kconfig files aren't compiler inputs.

> [!NOTE]
> TODO: when nbgv 3.11 (wildcard support in `pathFilters`) is released as stable, consider emitting the wildcards directly instead of expanding them, so new boards don't require regenerating the files.

## Scripts

### Update the path filters

Run after changing `versions/pathfilters.json` or adding/renaming/removing boards or folders:

```powershell
pwsh versions/Update-PathFilters.ps1
```

Commit the spec and the regenerated `version.json` files together.

To only verify (no changes written, exits with 1 if anything is out of date), e.g. before opening a PR:

```powershell
pwsh versions/Update-PathFilters.ps1 -Check
```

### Coverage check

Verifies that every repository file compiled into an image is matched by that image's path filters. It reads the inputs of `<image>.elf` from the ninja deps log, so it needs a **complete ninja build**:

```powershell
cmake --preset ORGPAL_PALTHREE
cmake --build build
pwsh versions/Test-BuildCoverage.ps1 -BuildDir build -Component nanoBooter -Platform ChibiOS
pwsh versions/Test-BuildCoverage.ps1 -BuildDir build -Component nanoCLR -Platform ChibiOS
```

- Exit code 1 and a list of uncovered files means the spec must be fixed: add the missing paths (or narrow an exclusion), regenerate, and re-run.
- Uncovered *CMake configure inputs* are only listed in the log, unless `-StrictConfigureInputs` is set. Those excluded on purpose (e.g. other platforms' CMake files) aren't reported.
- `-ShowUnused` lists include filters that don't match anything in that build: candidates for tightening, as long as no other target of the platform uses them.
- It only checks the target that was built. Use a reference target per platform that enables most features.

When to run it:

- After changing the spec, especially the booter lists or any exclusion.
- After changing how sources are assembled for a platform (CMake modules, target `CMakeLists.txt`).
- When adding a new platform or vendor.

## In Azure Pipelines

Both scripts run in CI. Path filter validation failures and uncovered compiled files **fail the build** (PR, branch and nightly) and are reported as error annotations in the build summary and the PR checks, with the steps to fix them. Uncovered CMake configure inputs are informational: they only fail with `Test-BuildCoverage.ps1 -StrictConfigureInputs`, which CI doesn't use.

| Check | Where | On failure |
|---|---|---|
| `Update-PathFilters.ps1 -Check` | start of the `Build_Pre_Checks` job (`azure-pipelines-templates/check-version-path-filters.yml`) | no firmware is built |
| `Test-BuildCoverage.ps1` | after the build step of every firmware job (`azure-pipelines-templates/check-version-coverage.yml`), for each image built | the job fails before packaging and publishing |

- The coverage check only covers the targets built in that run. A PR changing files under `versions/` (other than docs) triggers the core build, so the check runs.
- Jobs that don't pass `versionLeaf` to `nb-gitversioning.yml` (community targets, WIN32, POSIX) aren't checked.
