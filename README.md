# Clearspace UI Native DualSense Compatibility

**v1.0.1** | VexenDeimos | GPL-3.0-or-later

Standalone SFSE companion for [Clearspace UI - Inventory Mod](https://www.nexusmods.com/starfield/mods/18708) 5.1 by Beelrose. Adds native DualSense and DualSense Edge support without replacing the original mod files. Starfield Advanced DualSense (SAD) is optional for USB and required for Bluetooth gameplay support.

## Features

- Native D-pad and left-stick navigation, including the original custom inventory actions and PlayStation button prompts.
- Touchpad: Compare to Equipped. Create: Search Items. L2 + touchpad: Gear Cards.
- With SAD loaded, restores missing focus events for vertical D-pad and left-stick navigation and horizontal left-stick navigation in the personal inventory grid. Existing horizontal D-pad feedback is preserved. No additional click when selection cannot move.
- Works with vendor Buy/Sell, container, ship cargo and companion inventory. SAD navigation feedback works in the personal inventory and was reported working in the container menu; vendor movement clicks are a known limitation.

## Requirements and installation

- Starfield 1.16.244.0 and compatible SFSE.
- Clearspace UI - Inventory Mod 5.1, with either the standard DLL or the optional Clearspace UI - Modular Outfit System Compatch 1.1 DLL. Install the MOS compatch and its dependencies normally if you use MOS. Both exact binary variants are recognized automatically; see the binary reference notes.
- Native DualSense or DualSense Edge. SAD is optional over USB and required over Bluetooth.

Install `ClearspaceUI_DualSenseCompatibility.dll` in `Data/SFSE/Plugins`, preferably as a separate mod in your mod manager. Keep the active InventoryDoll.dll, SWFs and configuration from your chosen Clearspace variant installed and enabled. If using the MOS compatch, let its files win conflicts against the base mod as intended by the original author. Do not install another copy of this companion. No companion configuration is required. Disable this companion for Xbox controllers or software emulating XInput. Use one native Sony controller at a time. Restart the game after changing the controller configuration or enabling/disabling plugins. To uninstall, remove or disable only the companion DLL.

## v1.0.1 validation

Both supplied DLL variants passed offline SHA-256, PE, code-reference, resolver, cache and original frame ownership reference checks. Profile selection is covered by portable tests. The v1.0.1 candidate was built and tested in-game with both the standard and MOS variants. Controller functionality was reported working in both configurations; the MOS log confirms successful profile detection, native USB input and SAD inventory focus-event dispatch. The full controller configuration matrix below is from the earlier standard-build release, not a separate exhaustive MOS test matrix. The release changes documentation and the startup log banner only relative to the tested v1.0.1 candidate. Vendor audio remains outside scope.

## Tested configurations (v1.0.0 standard build)

The v0.1.10 release candidate passed 34 of 35 in-game checklist items after a follow-up correction to the vendor audio result. All navigation, stability, controller shortcut and connection tests passed. v1.0.0 changes only version metadata, the startup log banner and documentation; runtime logic is unchanged. The release DLL must be rebuilt from this source.

| Controller | USB with SAD | USB without SAD | Bluetooth with SAD |
|---|---|---|---|
| DualSense | Pass | Pass | Pass |
| DualSense Edge | Pass | Pass | Pass |

| Test group | Result |
|---|---|
| Stability and input switching | 5/5 |
| SAD navigation feedback | 12/12 |
| Controller shortcuts and standalone behavior | 4/4 |
| Additional inventory interfaces and transfers | 7/8 (vendor SAD movement clicks missing) |
| Controller configurations | 6/6 |
| Total | 34/35 |

## Known limitations

- SAD movement clicking is missing in vendor menus. Vendor navigation and transactions remain functional. The optional feedback correction in this release is scoped to the personal inventory grid; vendor feedback is deferred to a future revision.

- A longer exit-to-desktop delay was observed with Modular Outfit System installed, including when tested without this companion. The exact cause is unconfirmed. Allow the game time to finish shutdown before forcing it closed.
- Vendor character-preview flickering was independently reproduced with both SAD and this companion disabled, including keyboard/mouse navigation. The underlying cause is unconfirmed and is outside this compatibility patch.
- Rapid held-scroll audio cadence is not corrected by this release. This may involve SAD or the original menu's event behavior. Discrete personal inventory navigation clicks passed testing.
- Physical Xbox/XInput controller support was not tested and is outside the companion's scope. Disable the companion when using Xbox or emulated XInput.
- The binary reference checks intentionally reject unreviewed InventoryDoll versions and unsupported game runtimes. Future updates may require a compatibility update; do not bypass the checks.

## Build from source (Windows)

Requires xmake 3.0.0 or later, Visual Studio x64 C++ tools (tested with VS 2026), and the reviewed CommonLibSF dependency at commit `b5817cfbc2459661760e9b03ada702aa706369a8`. Place `CommonLibSF-libxse` alongside the companion source directory. Initialize the dependency's submodules as required.

```powershell
Set-Location C:\Projects\Starfield\ClearspaceUICompatibility
xmake clean -a
xmake f -c -p windows -a x64 -m releasedbg
xmake build clearspace-input-tests
xmake run clearspace-input-tests
xmake build ClearspaceUI_DualSenseCompatibility
```

Output: `build\windows\x64\releasedbg\ClearspaceUI_DualSenseCompatibility.dll`.

Optional read-only original binary verification: `python tests/reference.py <path-to-InventoryDoll.dll>`.

## Technical overview

The companion validates the exact original DLL and exchanges its private resolved XInputGetState cache with a scoped read-only Sony HID bridge. Fresh, unique native Sony reports take precedence for InventoryDoll only; otherwise the original XInput result is preserved. No virtual controller or synthetic game input events are injected. With SAD detected, a second verified private frame-function cache permits pre-frame observation of grid selection and dispatch of the original focus event only after a matching movement. No permanent SFSE task, persistent GFx event listener, original executable instruction changes, or original asset replacements are required. See [binary reference notes](docs/binary-reference.md).

Log: `Documents\My Games\Starfield\SFSE\Logs\ClearspaceUI_DualSenseCompatibility.log`. Include it when reporting issues, together with controller model, connection type, SAD status, game and original mod version, and reproduction steps.

## Credits and license

Original Clearspace UI - Inventory Mod by Beelrose. Companion by VexenDeimos. Native HID bridge code is reused from the author's LeanSF compatibility project. This companion is GPL-3.0-or-later; see [LICENSE](LICENSE). No original mod DLL, SWFs, game assets, or SAD files are redistributed. The original mod is a separate requirement.
