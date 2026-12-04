# Yarns Menu - native (.so) for Quest / Android IL2CPP

Press A (right controller) to show/hide the menu in VR. Trigger clicks + drags sliders.
Hold grip for Pull Mod.

## 1. Build the .so (no PC needed)
1. Create a GitHub repo and upload this folder's contents.
2. Actions tab -> "build-so" -> Run workflow.
3. Download the `libyarnsmenu` artifact -> libyarnsmenu.so

(Or locally: cmake with the Android NDK toolchain, ABI arm64-v8a.)

## 2. Inject with MT Manager
1. Open the game APK in MT Manager -> View.
2. Put libyarnsmenu.so in `lib/arm64-v8a/`.
3. Open classes.dex with DEX Editor++ -> find the launcher/Unity activity
   (usually com.unity3d.player.UnityPlayerActivity or the game's own subclass).
4. In its onCreate, right after the `invoke-super` line, add:

       const-string v0, "yarnsmenu"
       invoke-static {v0}, Ljava/lang/System;->loadLibrary(Ljava/lang/String;)V

   (bump `.locals` by 1 if v0 is already used)
5. Save, sign the APK (MT Manager's signer), reinstall.

## Game-specific names
Top of src/main.cpp: HOOK_CLASS, PLAYER_CLASS, field names, RIG_CLASS, POLLER_CLASS.
Defaults are Gorilla Tag style guesses. Dump your game with Il2CppDumper to get the real ones.
