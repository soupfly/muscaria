# Building Soupfly's Krita

## On the Steam Deck

```bash
scp build/deck-build-apk.sh build/*.patch deck@steamdeck.local:Projects/soupflys-krita-build/bin/
ssh deck@steamdeck.local 'systemd-run --user --unit=sk-build --collect bash -lc "~/Projects/soupflys-krita-build/bin/deck-build-apk.sh"'
```

The APK lands in `~/Projects/soupflys-krita-build/out/` on the Deck. The first build takes
about 45 minutes; after that only changed files are rebuilt. `--clean` starts the build tree
again, and `--branch` picks another Krita branch (default `krita/6.0`).

## Our changes to Krita

Until there is a fork repository, our changes are kept as patch files in this folder.
The script applies them, in name order, to a clean checkout of Krita before each build.

- `0001-soupfly-package-id-and-signing.patch`: package id `com.soupfly.krita`, so it installs
  beside the real Krita, signing with our own key, and the name "Soupfly's Krita" on the
  phone. It is still a debug build: you can debug it, and `adb shell run-as com.soupfly.krita`
  can read its files.

## Signing key

- Key: `soupfly-krita.jks` (PKCS12, alias `soupfly-krita`, RSA 4096, valid until 2056),
  with its password in `keystore-pass.txt`.
- Certificate SHA-256: `46:47:5D:9E:98:0F:6E:E9:D1:C7:1C:09:1F:35:2F:B1:37:69:1E:76:45:EB:E1:EB:6F:4B:5B:01:E7:1E:FF:3D`
- Copies: the Deck, in `~/Projects/soupflys-krita-build/keys/`, and the laptop, in
  `~/.config/soupflys-krita/keys/`.
- Never put the key or its password in git or in a public place. Keep at least two copies:
  if the key is lost, installed copies can't be updated (only uninstalled, losing their
  data), and anyone with the key can make updates that look like ours.
