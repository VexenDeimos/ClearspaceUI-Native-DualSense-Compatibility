# Reviewed 5.1 binary

InventoryDoll.dll: 461312 bytes; SHA-256 e31126ce3599dd00ee6e99acc823a29f8ec491967d563ad74b918b11b14fecbf; image size 0x76000. All values below are RVAs, not disk offsets.

| RVA | Evidence |
|---|---|
| 0x1dc20 | Poll helper, lazy load of xinput1_4, xinput1_3, xinput9_1_0, then GetProcAddress; loops indices 0..3 until success |
| 0x1dc79 | Indirect call to resolver through IAT 0x510f0 |
| 0x1dc7f | Return address and store of resolved pointer at 0x6e5a0 |
| 0x6e5a8 | Lazy initialization flag, read only by companion |
| 0x1e2a6 | First caller, checks XInput button mask 0x0100 |
| 0x1e95f | Second caller, publishes ModGamepadConnected and processes input |
| 0x1eb19 | Native consumer tests triggers and stick button masks in XInput layout |

The cached pointer has no other RIP-relative references in the disassembly except its initial store and two reads in the poll helper. All checked code uses relative addressing and is compared to the pinned file. v0.1.1 invokes the verified original helper once during initialization if needed, then exchanges the resolved cache pointer. The full helper including its final return is verified. The original IAT and initialization flag are not written. No executable detours or MinHook are required.

Additional input evidence from the exact 5.1 DLL: RVA 0x1f451 tests D-pad Up (mask 0x1) or positive left-stick Y above 20000; 0x1f56b selects navigation request 1 (initial Up), 0x1f570 selects 9 for repeat. RVA 0x1f6b4 references ModNavRequest; 0x1f779 publishes the request. RVA 0x1eb1c and 0x1eb2b check the triggers against 100. The inventory SWF's ModGridKeyDown stops propagation of Keyboard.UP if ModGamepadGridUpAllowed and the target is inside the item list. Its ModApplyInputRequests consumes ModNavRequest and calls ModHandleNavigation. The original native poll logic uses LB for equipment focus and LT/RT for tab/shortcut actions; not every shoulder/trigger has a standalone action in every menu. No original scripts or assets are distributed.

The six original SWFs contain ModGamepadConnected, ModUsingGamepad, ModNativeKeyCap, PSN_, Xenon_, playstation and PLATFORM_PS4 strings. This is evidence of an existing glyph selection mechanism, not proof of correct native PlayStation rendering. No SWF assets included or edited.

v0.1.2: ContainerMenu.ModMosBuild constructs GEAR CARDS from LT + View. InventoryDoll reads LT > 100 at 0x1eb1c, BACK mask 0x20 at 0x1eb9e, detects the combined edge at 0x1ed9d–0x1edc3 and publishes ModMosFocusRequest (string RVA 0x546d8). At 0x1f539 it tests BACK and at 0x1f80b–0x1f890 publishes ModOpenSearchRequest (string RVA 0x54680) on its rising edge when no gear chord/focus is active. The original SWF consumes these requests. The native bridge maps the physical touchpad click to BACK, not Create. No original file or executable code changes.


v0.1.3: the same original binary and references apply. The touchpad-only mapping from v0.1.2 conflicts with native Compare to Equipped (reported in live testing). The bridge now forwards View on Create or physical touchpad click with LT > 100. The latter matches the original unsigned threshold check at RVA 0x1eb1c. No new offsets, hooks or original-file changes.

## v0.1.7 optional frame-local feedback references

The original InventoryMenu frame wrapper at RVA 0x1d540 loads the active menu movie at offset 0x88, obtains its root, polls input via 0x1e430 and calls its saved original game function through RVA 0x6e4a8 at RVA 0x1d5ea (RCX menu, RDX original second argument; no return value consumed). The wrapper continues using the menu after this call. Its setup at 0x21647–0x216dc verifies Starfield.exe+0x4c83268 contains Starfield.exe+0x15e7cd0, stores the original pointer at 0x6e4a8 and installs 0x1d540 into that vtable slot. The companion verifies these live spans and ownership, then exchanges only the saved pointer in the original DLL; no additional game vtable modification. The native navigation request code at 0x1f545–0x1f59f emits 1 for initial Up, 9 for repeat Up, and 2 for Down. The experiment accepts 1/2 only and requires exact observed row change plus request consumption across the original frame. The actual AS3 execution timing and absence of duplicate sound require hardware verification.

## v0.1.8 delayed observation

No new binary offsets or pointer exchanges. v0.1.7 live log confirmed that pre-frame read saw request 2 at selected index 0; no dispatch was logged. The original native request writer branches past the write when no request is produced (0x1f637–0x1f639). v0.1.8 checks later pre-frame snapshots rather than requiring consumption during one specific game callback. The actual scheduling is a hypothesis; live logs report the next selection and request.

## v0.1.9 observed request ordering

No new offsets or native hooks. The v0.1.8 live log records both `request 2 -> 0` and `request 2 -> 2` with a verified five-column grid selection change. The latter was cancelled by the prior policy. Accept 0 or the same request after the expected movement; final dispatch checks the exact live request against the observed scalar snapshot. All pre-frame lifetime, focus and input checks remain unchanged.

## v0.1.10 horizontal stick feedback

Original native writer checks D-pad Left mask 0x04 or negative LX at RVA 0x1f49f–0x1f4b5; Right mask 0x08 or positive LX at 0x1f4c8–0x1f4da. The writer assigns request 3 at RVA 0x1f5bb and 4 at RVA 0x1f5de. The existing verified reference is extended with the 0x1f59f–0x1f5e2 branch bytes; no new hook or pointer exchange. Horizontal fallback only applies when the source sample has no mapped buttons and isolated horizontal left-stick input. It requires an actual signed one-index move (no assumed wrap or category change) and the same request or 0, within the same live menu context. Duplicate audio remains a hardware test because the logs do not include all original game audio events.

## v1.0.0 release

The v0.1.10 implementation passed 34 of 35 in-game checklist items after follow-up correction of the vendor feedback result, including personal inventory horizontal analog feedback, duplicate prevention, grid boundaries, both controller models and USB/Bluetooth configurations. Vendor SAD movement clicking is missing and deferred; vendor navigation remains functional. v1.0.0 changes metadata, startup banner and documentation only. Historical experiment notes above describe earlier revisions, not outstanding failures in the release candidate.

## v1.0.1 MOS Compatch 1.1 binary profile

Reviewed from the supplied optional archive. InventoryDoll.dll: 459776 bytes; SHA-256 `0b4bb0ec3d18bafeb827f206c9978a34ffecf02783d075453582f7f20b1b0485`; PE image size 0x75000; import RVA 0x6a0f4. The original standard 5.1 profile is unchanged.

| Reference | MOS RVA |
|---|---|
| Original XInput leaf helper | 0x1d400 |
| Resolver IAT (GetProcAddress) | 0x510f0 |
| Resolver return/store | 0x1d45f |
| XInputGetState string | 0x541b8 |
| Resolved cache / init flag | 0x6d5a0 / 0x6d5a8 |
| Callers | 0x1da86 / 0x1e13f |
| Trigger consumer | 0x1e2f9 |
| InventoryMenu wrapper / original frame cache | 0x1cd20 / 0x6d4a8 |
| Original frame call / store | 0x1cdca / 0x208fd |
| Original frame setup | 0x2088b |
| Vertical and horizontal request writer | 0x1ed25 / 0x1ed7f |

The original game vtable slot (0x4c83268) and expected original game frame (0x15e7cd0) are unchanged. The original helper still resolves XInput and polls slots 0..3; both callers and trigger-consumer spans match the base build byte for byte. The frame call, cache store, wrapper destination, request values and resolver import are checked against the actual variant. No wildcard signature or fallback offset is used. The six MOS SWFs have the expected navigation, grid, focus, search and Gear Cards identifiers; their full ActionScript semantics have not been independently audited. In-game v1.0.1 candidate testing confirmed the MOS profile, native USB bridge and SAD vertical focus-event dispatch in the log, and controller functionality was reported working. Standard-build regression testing was also reported successful. This is not exhaustive validation of all MOS configurations. No upstream DLL or SWF is redistributed.
