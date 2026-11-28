# DMC Native Reader — public product entry point

DMC Native Reader is the standalone read-only C++23 resource viewer for Devil May Cry 3: Special Edition in Devil May Cry HD Collection. The [Native Reader repository](https://github.com/VrUaCom/DMC-Native-Reader) and [release notes](https://github.com/VrUaCom/DMC-Native-Reader/releases) are authoritative for platform-specific behavior. [Nexus Mods](https://www.nexusmods.com/devilmaycryhdcollection/mods/533) is an additional distribution channel.

## Two evidence layers

- `site/native-reader-releases.json`: public GitHub release metadata (tag, date, exact uploaded package name, reported size and optional GitHub digest). This is not independent byte verification, source-commit verification or runtime acceptance. Each platform shows its most recently published package-bearing tag; multiple files within it remain distinct.
- `site/tool-catalog.json`: independently reviewed package and capability records with pinned source and byte-verification date. Keep these records distinct; do not automatically promote API metadata into the reviewed catalog.

## Refresh

Run `python tools/site_native_reader_releases.py --refresh` to refresh the public inventory, then build with `python tools/build_discovery_site_v3.py --output _site`. The scheduled Pages workflow refreshes this metadata in the build workspace before publication, without modifying source or artifact bytes. A refresh error fails closed instead of publishing fabricated metadata. The committed snapshot supports deterministic offline builds and tests.

The product page, downloads and capabilities share the same inventory renderer. Generated sitemap, canonical URLs, social tags and IndexNow use the existing site pipeline. A successful deployment does not guarantee search indexing or rank. Real screenshots and demonstrations must be added only from approved project media.
