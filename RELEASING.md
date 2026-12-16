# Releasing Pathogen

Every push to `main` and every pull request is built and tested by
[.github/workflows/build.yml](.github/workflows/build.yml):

| Job | What it does |
|---|---|
| Core and Move module tests | engine tests, Move module checks, `plugin/ui/parameters.*` up to date |
| Move module | aarch64 cross build (`scripts/build-move.sh`), then its tests on an arm64 machine |
| macOS | universal (Apple Silicon + Intel) AU, VST3, Standalone; engine tests, `auval`, pluginval; installer |
| Windows | x64 VST3 and Standalone; engine tests, pluginval; installer |

Each run keeps its installers and the Move module as downloadable artifacts (unsigned except on releases).

## Cutting a release

```sh
scripts/release.sh 0.7.0
```

This bumps `VERSION` (the one place the version lives) and `move/module.json`, commits, makes a
signed tag `v0.7.0` and pushes both. The tag's build then:

1. signs the macOS plug-ins and app with your Developer ID, notarizes and staples them, and builds a
   signed, notarized installer;
2. creates the GitHub release with `Pathogen-0.7.0-macOS.pkg`, `Pathogen-0.7.0-Windows-Setup.exe`
   and `pathogen-module.tar.gz`;
3. updates `release.json` on `main`, which is what Schwung Manager on the Move reads to offer the
   update. (So `git pull` before your next commit; `scripts/release.sh` does it for you.)

If a tag's build fails, fix the problem, delete the tag (`git tag -d v0.7.0; git push origin :v0.7.0`)
and run the script again with the same version.

## One-time setup: Apple signing secrets

The macOS release build needs five repository secrets (GitHub → Settings → Secrets and variables →
Actions → New repository secret). Nothing else in the repo needs secrets.

### 1. Developer ID certificates → `MACOS_CERTIFICATES_P12`, `MACOS_CERTIFICATES_PASSWORD`

1. In Xcode → Settings → Accounts → your team → Manage Certificates, add a
   **Developer ID Application** and a **Developer ID Installer** certificate (or create them at
   developer.apple.com → Certificates; only the Account Holder can create Developer ID certificates).
2. In Keychain Access → My Certificates, select both (each with its private key), right-click →
   Export 2 items… → `.p12`, with a strong password.
3. Store them:
   ```sh
   base64 -i Certificates.p12 | gh secret set MACOS_CERTIFICATES_P12
   gh secret set MACOS_CERTIFICATES_PASSWORD   # paste the export password
   rm Certificates.p12
   ```

### 2. Notarization key → `NOTARY_API_KEY`, `NOTARY_API_KEY_ID`, `NOTARY_API_ISSUER_ID`

1. App Store Connect → Users and Access → Integrations → App Store Connect API → Team Keys →
   generate a key with the **Developer** role. Download `AuthKey_<KEYID>.p8` (only possible once).
2. Store it, with the Key ID and the Issuer ID shown on that page:
   ```sh
   base64 -i AuthKey_XXXXXXXXXX.p8 | gh secret set NOTARY_API_KEY
   gh secret set NOTARY_API_KEY_ID      # the key's ID
   gh secret set NOTARY_API_ISSUER_ID   # the Issuer ID above the key list
   ```
   Keep the `.p8` somewhere safe (a password manager) or delete it; a new key can be made any time.

A tag build stops with an error if any of these is missing, so a release is never published unsigned.

## Windows signing

The Windows installer is not code-signed yet, so SmartScreen warns on first install ("More info →
Run anyway"). Signing needs a certificate from a CA or Azure Trusted Signing; the installer step is
the place to add it.

## The Move: Schwung module catalog

To make Pathogen installable from Schwung Manager, open a pull request on
[charlesvestal/schwung](https://github.com/charlesvestal/schwung) adding to `module-catalog.json`:

```json
{
  "id": "pathogen",
  "name": "Pathogen",
  "description": "Virtual analog synth: morphing oscillators, sync, FM, dual filters, unison, mod matrix, arp, effects, mutation",
  "author": "dpaskvan",
  "component_type": "sound_generator",
  "github_repo": "dpskvn/pathogen",
  "default_branch": "main",
  "asset_name": "pathogen-module.tar.gz",
  "min_host_version": "0.11.5"
}
```

Do this after the first release, once `release.json` exists on `main`.
