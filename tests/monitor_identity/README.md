# Windows monitor identity regression tests

The DirectX screen grabber saves `MONITOR:<StableMonitorId>`, not a GDI
`\\.\DISPLAYn` name, adapter description, friendly model name, or device interface
path. The identifier is opaque: its contents and case are preserved.

## Implementation and compatibility

- Requires Windows 10 version 1809 or newer, a matching Windows SDK with C++/WinRT
  headers, and the existing C++20 toolchain. Links `windowsapp` and `user32`.
- `DisplayManager.GetCurrentTargets()` supplies each monitor's `StableMonitorId`.
  Adapter LUID and adapter-relative target ID join this information to active
  `QueryDisplayConfig` paths. The source GDI name then identifies the *current*
  DXGI output. None of these transient connector/source IDs enter the saved key.
  The device interface path is only a cross-snapshot consistency guard against
  reused target IDs during hotplug; the opened duplication is revalidated before
  capture starts.
- Friendly names, current GDI names and adapter descriptions are separate UI
  labels (`systemGrabbers.mode_names`); the existing `modes` array still contains
  configuration values. Other screen grabbers and older servers retain their
  existing labels through the frontend fallback.
- Existing `auto` and `MULTI-MONITOR|<adapter>` configurations remain supported.
  Auto uses the previous enumeration's sort order, not the new opaque ID order;
  in particular, a multi-monitor entry retains its previous priority.
  An old manual `\\.\DISPLAYn|<adapter>` selection must be reselected and saved in
  the screen capture settings once. Automatic migration would risk preserving an
  already swapped assignment, because the old value does not identify hardware.
  The form preserves legacy or disconnected selections instead of coercing them
  silently to `auto` when another setting is saved.
- Missing monitors, unavailable identity APIs, empty/duplicate stable IDs and
  ambiguous cloned sources are not resolved to an arbitrary monitor or a GDI
  number. Manual selection waits for the same ID and retries. Individual cloned
  monitors cannot be selected independently through one duplicated desktop source.

Microsoft documents that StableMonitorId survives changes of adapter and
connector, unlike DeviceInterfacePath. There are hardware limitations: completely
identical monitors can receive connector-qualified IDs, and monitors exposing
different hardware information on different input ports can have different IDs.
This is not a guarantee against every dock/EDID/monitor-input change.

References:

- [StableMonitorId and its stability limits](https://learn.microsoft.com/en-us/uwp/api/windows.devices.display.core.displaytarget.stablemonitorid)
- [AdapterRelativeId corresponds to the DisplayConfig target ID](https://learn.microsoft.com/en-us/uwp/api/windows.devices.display.core.displaytarget.adapterrelativeid)
- [GetCurrentTargets](https://learn.microsoft.com/en-us/uwp/api/windows.devices.display.core.displaymanager.getcurrenttargets)

## Build and run (without Qt or other HyperHDR dependencies)

From the repository root, using a Visual Studio developer terminal:

```powershell
cmake -S tests/monitor_identity -B build/monitor-identity-tests
cmake --build build/monitor-identity-tests --config Release
ctest --test-dir build/monitor-identity-tests -C Release --output-on-failure
```

The deterministic checks cover GDI renumbering, reversed enumeration order,
identical model names, adapter changes, missing monitors, discovery failure,
empty/duplicate IDs and fully/partially resolved clone sources. They use explicit
checks, so assertions remain active in Release builds. If Node.js is available,
CTest also runs the actual frontend option builder in a sandboxed JS context,
checking label/value separation, missing/legacy selections, `auto`, multi-monitor
and compatibility with servers without the optional labels. It can also be run
with `node tests/monitor_identity/MonitorSelectionTest.js`.

Optional read-only live checks (require an interactive extended-desktop session):

```powershell
.\build\monitor-identity-tests\Release\monitor_identity_tests.exe --list
.\build\monitor-identity-tests\Release\monitor_identity_tests.exe --check-dxgi
```

The latter verifies the real DXGI adapter/output-to-stable-ID join used by the
grabber. Neither command changes the display configuration or HyperHDR settings.

For an end-to-end test of a complete HyperHDR build:

1. Select one physical screen in the screen capture settings and save.
2. Restart HyperHDR and verify that the same screen is captured.
3. Change the primary screen, reorder/reconnect screens or reboot so GDI display
   numbers change; verify the saved ID and captured physical monitor stay the same.
4. Disconnect the selected monitor: capture must wait/retry rather than use the
   remaining monitor. Reconnect it and verify capture resumes.
5. Check `auto` and multi-monitor capture, and repeat discovery after sleep/wake.

The standalone tests do not compile or exercise the complete Qt application,
web UI or Desktop Duplication frame capture pipeline.
