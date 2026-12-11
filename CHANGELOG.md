# Changelog

## v1.0.1

- Recognize the exact Clearspace UI - Modular Outfit System Compatch 1.1 InventoryDoll.dll alongside the original 5.1 build.
- Select matching input and optional SAD feedback reference profiles automatically, retaining exact SHA-256, PE and live-byte checks.
- Preserve controller translation, feedback policy and original-file ownership checks.
- Offline binary checks and portable tests passed. The development candidate was built and tested in-game with both variants; controller functionality was reported working. The MOS log confirms native USB input and SAD inventory feedback activation.
- Observed MOS exit-to-desktop delay also occurs without this companion; exact cause unconfirmed. No shutdown or vendor audio changes.
- Public release retains the tested implementation, with only documentation and startup log wording updated.

## v1.0.0

First public release. Promotes the hardware-validated v0.1.10 candidate with no functional changes.

- Native DualSense and DualSense Edge support for Clearspace UI - Inventory Mod 5.1.
- USB support with or without SAD; Bluetooth with SAD.
- Native controller navigation and PlayStation prompts; touchpad comparison, Create search and L2 + touchpad Gear Cards.
- Optional SAD focus feedback for missing personal inventory grid navigation events, with actual-selection and menu-context checks.
- Tested vendor, container, cargo and companion inventories and item transfers.
- 34 of 35 release-candidate checklist tests passed after follow-up confirmation that vendor SAD movement clicking is missing. All functional navigation and controller tests passed.

Known limitations: SAD movement clicking in vendor menus is deferred; vendor character-preview flicker reproduced without either companion or SAD; continuous held-scroll feedback cadence is not addressed. Xbox/XInput hardware is outside testing scope. Earlier v0.x revisions were internal development builds, not public releases.
