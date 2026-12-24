# Windows meme sample library

The eight WAVs are release assets kept outside the public source repository.
The public source build includes the built-in Tag and supports importing files.
With `-BundleMemeSamples`, the Windows resource compiler embeds the supplied
WAVs into the standalone, CLAP and VST3 binaries.

The project owner confirmed redistribution of these clips with SoSorry.
See [Third-party notices](../THIRD-PARTY-NOTICES.txt) for their origin. Source
preparation and crop values are recorded in `promo/samples_v2/manifest.json`.

`python scripts/prepare-meme-library.py` rebuilds the WAVs from the existing
prepared source clips. It applies the manifest's crop and a short fade at both
ends. The release build reads those local WAVs directly. The resource
IDs, display names and menu groups live in `resources/sample-library.inc`.
