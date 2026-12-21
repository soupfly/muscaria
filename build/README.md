# Building Muscaria

## On the Steam Deck

```bash
scp build/build-apk.sh build/ci-job.sh build/*.patch deck@steamdeck.local:Projects/muscaria-build/bin/
ssh deck@steamdeck.local 'systemd-run --user --unit=sk-build --collect bash -lc "~/Projects/muscaria-build/bin/build-apk.sh"'
```

The APK lands in `~/Projects/muscaria-build/out/` on the Deck. The first build takes
about 45 minutes; after that only changed files are rebuilt. `--clean` starts the build tree
again, and `--branch` picks another Krita branch (default `krita/6.0`).

## On GitHub

`.github/workflows/build-apk.yml` runs the same `build-apk.sh` (with docker) whenever
something in `build/` changes on `main`, or by hand from the Actions tab ("Run workflow").
The APK is attached to the run as the `muscaria-arm64-v8a` artifact for 30 days. The
compiler cache is kept between runs, so later runs are quicker than the first.

To sign with our key, the repository needs two secrets (Settings, Secrets and variables,
Actions): `MUSCARIA_KEYSTORE_B64` (the key file in base64) and `MUSCARIA_KEYSTORE_PASS`.
Without them the APK is signed with a throwaway debug key, and Android won't install it
over a Muscaria signed with ours (uninstall that first).

## Our changes to Krita

Until there is a fork repository, our changes are kept as patch files in this folder.
The script applies them, in name order, to a clean checkout of Krita before each build.

- `0001-muscaria-package-id-and-signing.patch`: package id `com.soupfly.muscaria`, so it installs
  beside the real Krita, signing with our own key, and the name "Muscaria" on the
  phone. It is still a debug build: you can debug it, and `adb shell run-as com.soupfly.muscaria`
  can read its files.
- `0002-muscaria-branding.patch`: our splash picture with a navy caption, no artist line,
  and "Muscaria" as the app's display name (the component name stays `krita`, so settings
  keep their usual place).
- `0003-muscaria-no-donation-popups.patch`: hides Krita's Google Play support offers,
  which can't work under our package name.
- `0004-muscaria-phone-interface-scale.patch`: first-start interface size for phones.
- `0005-muscaria-brushes.patch`: ships `Muscaria_Brushes_2.bundle`, copies it into an
  existing install if it's missing (Krita only does that when its version goes up), removes
  the bundles it replaced (the list `replaced`; Android's unpacked assets keep old files, so
  they're removed there too), starts with our G-Pen and Eraser, and opens the brush panel on
  the Muscaria tag.
- `0006-muscaria-touch-shell.patch`: adds every `.cpp` in `libs/ui/muscaria/` to the build
  (a glob, so new panels need no patch change), creates the touch shell with the main window, and makes the four-finger tap hide its bars. The shell's code is in
  `overlay/libs/ui/muscaria/`: the shell, the gallery, the colour, layer and filter panels,
  and the shared widgets in `KisTouchWidgets.h`. It's on by default on Android; the `MuscariaTouchShell` key
  in kritarc remembers whether the user switched to Advanced mode.
- `0010-muscaria-stroke-follows-one-finger.patch`: a finger stroke follows only the finger
  that started it, so a second finger can't pull it into a straight line. The event is
  narrowed to that finger in place (not copied), so it stays "spontaneous": Krita's outline
  tools cancel a stroke whose release isn't.
- `0013-muscaria-brush-files.patch`: brush files (`.kpp`, `.bundle`) opened from Files or
  shared to the app go to `KisTouchBrushFiles` (in `overlay/libs/ui/muscaria/`) instead of
  being opened as pictures, at start-up and while running; Android's share sheet
  (ACTION_SEND) can hand files to the app; and the app and activity are labelled
  "Muscaria" rather than "Krita" in the share and open-with lists.
- `0014-muscaria-fill-tool-reload.patch`: a `muscariaReloadConfiguration()` slot on the
  fill and enclose-and-fill tools. The touch fill panel (`KisTouchFillPanel`) writes the
  tool's config group and calls it, and the tool reads its settings again and updates its
  own options widget.
- `0015-muscaria-array-rulers.patch`: the multibrush tool reads `MuscariaArrayMode` and its
  settings from kritarc and, when set, repeats each stroke in a row, a grid, or smaller and
  smaller toward a point, instead of its own mirror and radial copies. Set by the Rulers
  menu's array panel (`KisTouchExtras`).
- `0016-muscaria-android-file-proxy.patch`: `KisAndroidFileProxy` returns a plain file path
  as it is. Before, it took the whole path as a file name and deleted it while "removing
  the old cached copy", so a sound track given as a file vanished when it was attached.
- `0017-muscaria-live-shape-tool.patch`: registers Muscaria's live shape tool
  (`MuscariaShapes::registerTool`, in `KisTouchShapeTool`) in `KisApplication::loadPlugins`,
  before the tool manager first reads the tool registry (it reads it only once).

`emulator/` has the tablet emulators used for testing, run on the Deck:
`make-avds.sh` makes `tab10` (1200×1920, 240 dpi) and `tab11` (2560×1600, 320 dpi), and
`tablet.sh start|stop|shot|adb` runs one headless and reaches it from the laptop as
`localhost:5557` through an ssh tunnel (set `DECK` if `steamdeck.local` doesn't resolve).
The arm64 APK runs there through Android's ARM translation. Don't run an emulator during
a build.

After the patches, `overlay/` is copied over the checkout: launcher icons, the splash
picture, the brush bundle and the touch shell's source. One overlay file replaces a
Krita file instead of adding one: `overlay/plugins/paintops/roundmarker/kis_roundmarkerop.*`,
Krita's quick brush with our outline mode. When Krita is updated, take its new copies of
those two files and add the outline parts again (marked "Muscaria"). Remake them with `python3 art/make_android_assets.py` and
`python3 art/make_brushes.py KRITA/krita/data/bundles` (the folder in Krita's source that
holds Krita 3's and 4's default bundles). An installed app keeps its copy of the brush
bundle, so a changed bundle that is released needs a new file name (`Muscaria_Brushes_3.bundle`
next), and the old name goes in patch 0005's `replaced` list. The Deck's build folder keeps
installed files too: delete the old bundle from `wd/` there. Copy it to the Deck with
the rest: `scp -r build/overlay deck@steamdeck.local:Projects/muscaria-build/bin/`.

## Signing key

- Key: `muscaria.jks` (PKCS12, alias `soupfly-krita`, RSA 4096, valid until 2056),
  with its password in `keystore-pass.txt`.
- Certificate SHA-256: `46:47:5D:9E:98:0F:6E:E9:D1:C7:1C:09:1F:35:2F:B1:37:69:1E:76:45:EB:E1:EB:6F:4B:5B:01:E7:1E:FF:3D`
- Copies: the Deck, in `~/Projects/muscaria-build/keys/`, and the laptop, in
  `~/.config/muscaria/keys/`.
- Never put the key or its password in git or in a public place. Keep at least two copies:
  if the key is lost, installed copies can't be updated (only uninstalled, losing their
  data), and anyone with the key can make updates that look like ours.
