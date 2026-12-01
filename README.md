# Reflex Flash Enabler

A small Windows utility for controlling the NVIDIA Reflex Flash Indicator in supported games. It calls the installed NVIDIA driver directly. A game must send Reflex flash markers for the square to appear on screen.

## Usage

1. Start the game.
2. Run `ReflexFlashGUI.exe` and approve the Windows administrator prompt.
3. Adjust the size, position, and flash duration. The preview shows the approximate size and placement on the primary display.
4. Click **Enable / apply**. Return to the game and left-click.
5. Click **Disable** to turn the indicator off. **Reset** restores the default values in the editor. Click **Enable / apply** again to send them to the driver.

The default preset uses a 160 × 160 px square at X 25%, Y 50%, with a 1000 ms duration. The dark square between clicks can be toggled separately.

## Reflex Verification HUD

Click **Show HUD** or **Hide HUD**, then restart the game. The HUD displays the Reflex mode, sleep calls, frame timings, and the count of flash trigger markers.

These buttons change only the HUD setting in the NVIDIA base driver profile. The setting applies to supported games, and the flash controls work independently. See the [NVIDIA Reflex Programming Guide](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideReflex.md#reflex-verification-hud) for driver and game profile requirements.

## Build

Requires Windows x64 and Visual Studio Build Tools with the C++ desktop development workload and a Windows SDK.

From an **x64 Native Tools Command Prompt for Visual Studio**, run:

```bat
build.cmd
```

The executable is written to `build\ReflexFlashGUI.exe`.

## Compatibility

The default driver request was confirmed in Counter-Strike 2 on a GeForce RTX 5070 Ti with NVIDIA driver 621.35. The GUI uses the same request. It relies on the undocumented `NvAPI_Reflex_FlashIndicatorSet` entry point, so compatibility can vary with the driver and the game.

If NVAPI reports error `-132`, check that the **NVIDIA Display Container LS** service is running and that the application was started with administrator privileges.

Interface inspiration: [Orbmu2k/NvidiaGsyncTweaks](https://github.com/Orbmu2k/NvidiaGsyncTweaks).
