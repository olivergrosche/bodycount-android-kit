# Bodycount for Android: build kit

Scripts and source code to build an Android app of **Bodycount** (Codemasters Guildford, 2011, Xbox 360) from your own disc.
It is a static recompilation based on the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) 0.16.1.

The 60 FPS support comes from [BodycountRecomp](https://github.com/nikolaygorb/BodycountRecomp) by Nikolai Gorb, the project for
Windows and Linux. If you want to play on a PC, use that one.

> This kit contains no game files and no ready-made app. You need your own legally owned copy of the game.
> **Do not share the APK you build:** it contains the translated program code of the game.
> This project is not affiliated with Codemasters or Microsoft.

## Status

I built this for myself and do not plan to develop it much further. Feel free to use the code or to take single fixes from it.

- Tested on one tablet only (Adreno 840, Android 16). Other devices may not work.
- The start of the first mission is playable, with correct picture and sound. Later missions are **not tested**.
- 51 to 60 FPS in quiet scenes, 36 to 47 FPS in busy ones. The GPU is the limit there.
- These tests were made with my private build. The kit is the same code without my debugging helpers. It builds from a fresh clone, but I
  have not run its app on the tablet.
- Most of the code and this text were written with AI assistance (Claude).

## What you need

- **The game:** "Bodycount (USA, Europe) (En,Fr,De,Es,It)", title ID `434D0839`, as a disc image. `setup.sh` checks `default.xex`
  (SHA-256 `0752cb31124ea952b6f44292f2c4a269e58f8c6bdf756c8192d385128b69f295`) and stops if it is another release.
- **A device** with a 64-bit ARM processor and Android 15 or newer, and about 8 GB of free space.
- **A computer with Linux or macOS.** On Windows, use WSL 2 and keep this folder inside the Linux file system, not under `/mnt/c`.
- About 15 GB of free disk space. A full build took 26 minutes on a PC with 8 cores and `JOBS=12`.

### Packages on Ubuntu 26.04

```bash
sudo apt install git cmake ninja-build zip unzip python3 openjdk-21-jdk clang lld libgtk-3-dev libx11-xcb-dev libxss-dev \
  libwayland-dev libwayland-bin wayland-protocols libxkbcommon-dev libdecor-0-dev libasound2-dev libpulse-dev libpipewire-0.3-dev
```

The SDK needs Clang 20 or newer.

### Android tools

Install the [command line tools](https://developer.android.com/studio#command-line-tools-only) and then these packages:

```bash
sdkmanager "platforms;android-35" "platforms;android-36" "build-tools;37.0.0" "platform-tools" "cmake;4.1.2" "ndk;30.0.16248370"
```

The scripts look in `~/android-sdk` (Linux) or `~/Library/Android/sdk` (macOS). If yours are somewhere else, set `ANDROID_HOME`,
`ANDROID_NDK_HOME` and `JAVA_HOME`.

## Build

```bash
./setup.sh "/path/to/Bodycount.iso"
```

This gets the SDK, applies the patches, translates the game code and builds the app. The last line shows where the APK is. If a step
fails, the log is in `logs/`, and you can run the script again. `JOBS=10 ./setup.sh ...` runs more steps at once (default 5).

After a change in `app/`, run `./build.sh`. After a change in `sdk/`, run `./build.sh sdk`.

## Install

```bash
adb install -r app/out/bodycount_android/Release/bodycount_android.apk
adb push "/path/to/Bodycount.iso" /storage/emulated/0/Android/data/io.super7.bodycount/files/game/bodycount.iso
```

- Uninstalling the app also deletes the disc image and your saves on the device.
- The app is signed with `~/.android/debug.keystore`, which is created if it does not exist. Keep that file: Android accepts an update
  only with the same key.

## Controls

- **Touch:** the left half walks, swiping on the right half looks around, a tap fires, double tap and hold keeps firing.
  LT (aim) switches on and off with a tap.
- **60 / 30** at the top left switches the frame rate. 30 is the original one.
- A real controller hides the touch controls.

## SDK patches

Each file in `patches/sdk/` is one topic. They are made for v0.16.1 and apply in this order.

| Patch | What it does |
|---|---|
| `01-android-apk-options` | Lets a project add Java files, its own activity, an icon and a version to the APK |
| `02-macos-host-without-vulkan-sdk` | Builds Android apps on macOS without the Vulkan SDK |
| `03-thread-start-suspend-race` | A thread that was suspended right after its start could sleep forever (the loading screen hung) |
| `04-occlusion-query-addresses` | Begin and end of an occlusion query may use two addresses. Before, everything counted as visible and lights shone through walls. Also no longer waits for the GPU at each query |
| `05-adreno-unpack-half` | Avoids `unpackHalf2x16`, which gives wrong results on the Adreno 840 (white screen in the game) |
| `06-android-stereo-audio` | Always stereo on Android, because six channels were silent on the test device |
| `07-android-present-queue` | Presents on a queue of its own, so drawing does not wait for it |
| `08-android-event-wait` | Keeps the event loop from using a full core |

Patches 04 and 05 also change the Vulkan renderer of Windows and Linux builds, patch 03 also changes Linux and macOS builds. I have
tested the game only on Android.

One more fix is a project setting: `[vector_math]` in `app/bodycount_manifest.toml` is `exact`. With the default, enemies lost their arms.

## Tests

Two small programs check single fixes without the game. They need a finished build.

```bash
tests/run.sh thread-linux   # patch 03, on the Linux computer itself
tests/run.sh thread         # patch 03, on the Android device
tests/run.sh gpu            # patch 05, on the Android device
```

`thread` also fails on Linux with the original SDK 0.16.1: there, 0 of 16 threads ran, and with the patch all 16 (Ubuntu 26.04 in WSL).

## Credits and licenses

- [BodycountRecomp](https://github.com/nikolaygorb/BodycountRecomp) by Nikolai Gorb, MIT: `app/src/timing/`, `app/patches.toml`,
  `app/default_functions.toml` ([license](LICENSES/BodycountRecomp.txt))
- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) by Tom Clay and contributors, based on Xenia, BSD 3-Clause. The files in
  `patches/sdk/` change its code and keep that license ([license](LICENSES/ReXGlue-SDK.txt))
- App icon based on "skull" from [Lucide](https://lucide.dev), ISC ([license](LICENSES/Lucide.txt))
- Everything else: MIT ([license](LICENSE)). The licenses do not cover the game.
