# The Android version

It needs JDK 17 or later and, from the Android SDK, platform 35, build tools 35, CMake
and NDK 28.2.13676358. `ANDROID_HOME` names the SDK's folder. In this folder:

    ./gradlew assembleRelease

The app is then `app/build/outputs/apk/release/app-release.apk`. The first build fetches SDL,
in the release that `CMakeLists.txt` names; `-PsdlDir=FOLDER` uses a copy you have.
`-Pabis=x86_64` builds for the emulator.

The version comes from git, as on the PC (`docs/development.md`), so clone the whole history.
`-PgameVersion=0.90` and `-PupdateSource=http://...` are only for testing updates.

No ROM goes into the app. The player chooses the file on the phone, and Android's backup
leaves the app's copy of it out.

## Signing

Without a key of your own, the app is signed with your PC's debug key: enough to install it by
hand, not to publish it. Android only updates an app that has the same key, and removing the app
deletes the save. An app with the debug key never looks for updates, because it couldn't install them. For your own key, set `MINARETS_KEYSTORE` (the file), `MINARETS_KEYSTORE_PASSWORD`,
`MINARETS_KEY_ALIAS` and, if it differs, `MINARETS_KEY_PASSWORD`. Keys never go into the repository.

## Testing

A debug build takes the options of the PC version:

    adb shell am start -n io.github.illum1nerdi.murderousminarets/.GameActivity --es args "--mute --no-crt"
