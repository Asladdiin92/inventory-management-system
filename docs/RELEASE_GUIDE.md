# Release & Distribution Guide

This guide covers how to publish automated Windows releases of **Inventory Management System** via GitHub Actions and Inno Setup.

---

## 1. Release Artifacts (Every Tagged Release)
Pushing a tag like `v1.0.0` automatically builds, tests, packages, and publishes:
1. `Inventory-Management-Setup-v1.0.0.exe` — Inno Setup Windows installer
2. `Inventory-Management-Portable-v1.0.0.zip` — Self-contained portable build (`portable.flag` included)
3. `SHA256SUMS.txt` — SHA-256 checksums for integrity verification
4. `Source code (zip / tar.gz)` — Automatically attached by GitHub

---

## 2. Publishing a Release

### Stable Release (`v1.0.0`, `v1.0.1`, `v1.1.0`)
```powershell
git add .
git commit -m "Prepare v1.0.0 release"
git tag v1.0.0
git push origin main --tags
```
*(Update `project(... VERSION x.y.z)` in `CMakeLists.txt` and `VERSIONINFO` in `resources/app.rc` for major/minor releases; CI also injects the tag version directly via `-DAPP_VERSION` and `/DAppVersion`.)*

### Pre-Release Channel (`v1.1.0-alpha.1`, `v1.1.0-beta.1`, `v1.1.0-rc.1`)
Any tag containing `-` (hyphen) is automatically flagged as a **Pre-release** on GitHub Releases so stable users stay on the latest stable release.

---

## 3. Code Signing (Future Setup)
The Inno Setup script (`installer/setup.iss`) and release workflow (`.github/workflows/release.yml`) include a hook for trusted Windows code signing:
- Add repository secrets when you obtain a trusted EV/OV code-signing certificate:
  - `WINDOWS_CERT_PFX_BASE64` — Base64-encoded `.pfx` certificate
  - `WINDOWS_CERT_PASSWORD` — Certificate password
- Signing verifies publisher identity and **reduces** Windows SmartScreen warnings, though new certificates/binaries can still trigger reputation prompts until download volume builds.

---

## 4. Safe Upgrades & Data Migration Checklist
Before shipping any release that changes `.dat` formats:
1. Keep backward compatibility in `Inventory::loadFromFile()` (legacy 4-column, 14-column, and 16-column rows all load safely).
2. Test launching the new executable against a **copy** of real existing `%LOCALAPPDATA%\InventoStore\` data.
3. Verify the **pre-upgrade backup** is created automatically in `backups\pre_upgrade_*\` (installer) and `backups\backup_*\` (app startup).
4. Run `inventory_tests.exe` and confirm all assertions pass.

---

## 5. Automatic Updates (Roadmap)
The versioning model (`APP_VERSION` + separate `dataDir`) is ready for an opt-in future updater:
1. Check `https://api.github.com/repos/Asladdiin92/inventory-management-system/releases/latest` only with **user consent**.
2. Compare semantic version against `APP_VERSION`.
3. Download `Inventory-Management-Setup-vX.Y.Z.exe` + `SHA256SUMS.txt`.
4. Verify SHA-256 checksum (and code signature when enabled) before prompting the user to install.
5. Let the installer create its pre-upgrade backup before replacing binaries.
