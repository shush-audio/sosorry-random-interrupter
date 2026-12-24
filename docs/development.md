# Building SoSorry

[English](../README.md) · [简体中文](../README.zh-CN.md)

## Build

The current release targets Windows x64. Use Git, PowerShell, CMake,
Visual Studio 2019 or 2022 C++ Build Tools and the Windows SDK.
NSIS is required to generate the installer. The build and packaging scripts
can also use portable CMake and NSIS installations under `.tools/`.

```powershell
./scripts/bootstrap-windows.ps1
./scripts/build-windows.ps1 -Package
```

The bootstrap script fetches pinned iPlug2, VST3 and CLAP dependencies and applies
the Windows CLAP and application icon patch. The public source builds without
the separately distributed WAVs. A release maintainer who has those assets can
build the full library using `./scripts/build-windows.ps1 -BundleMemeSamples -Package`.

The Windows build embeds its images, fonts and any bundled library WAVs in
all three binaries. It uses the static C++ runtime and keeps outputs
under `build-windows/out/`. The installer and portable ZIP archives are written
to `dist/`. Building does not deploy into DAW plugin directories.

### Windows release signing

The default package command produces files marked `unsigned` for testing. For
a signed release, use a trusted code-signing certificate with an accessible
private key in the Windows certificate store. Pass its public thumbprint:

```powershell
./scripts/build-windows.ps1
./scripts/package-windows.ps1 -Sign -CertificateThumbprint '<thumbprint>'
```

The signing script also accepts `SOSORRY_SIGNING_THUMBPRINT`,
`-MachineCertificateStore`, `-TimestampUrl`, and `-SignTool`. It signs staged
binaries, signs the uninstaller during NSIS compilation, then signs the setup
EXE. It checks the Authenticode signature and timestamp before exporting any
signed package. Windows shows the certificate's verified identity as the
publisher in the elevation dialog.

Linux and macOS sources and their historical validation remain in the repository.

## Tests & validation

```powershell
ctest --test-dir build-windows -C Release --output-on-failure
```

See the [validation report](validation.md) for Windows results and earlier Linux tests.

## License

SoSorry's own code is **MIT** (see [LICENSE](../LICENSE)). The following components retain their own licenses.

| Component | License |
|---|---|
| iPlug2 / WDL | zlib-style (permissive) |
| dr_wav | public domain / MIT-0 |
| NanoVG / NanoSVG | zlib |
| stb | public domain / MIT |
| Roboto font | Apache 2.0 |
| Patrick Hand, Space Mono fonts | SIL OFL 1.1 |
| LXGW WenKai (subsetted, renamed "SoSorry Zh") | SIL OFL 1.1 (`resources/fonts/OFL-LXGWWenKai.txt`) |
| Paper & grain textures | procedurally generated for this project (CC0) |

See the [audio credits and third-party notices](../resources/THIRD-PARTY-NOTICES.txt).
