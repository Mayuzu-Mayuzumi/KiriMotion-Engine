# Next version: virtual screen and monitor compatibility

This is a candidate on the same next-release branch as the startup selector. The main branch and v0.3.9 artifact remain unchanged; no automatic build is configured.

## Source and implementation boundaries

The pinned krkr2 windowEx implementation returns success without filling the result for monitor functions, and looks up a system metric without assigning its result. KiriKit already provides a single virtual desktop at 1920x1080 and a cursor position patch. Rather than adding another renderer or Windows emulation, the helper reuses KiriKit's `tTVPScreen` values and the existing ncbind TJS array/dictionary interfaces. The public wamsoft/windowEx source and its rectangle/monitor contract were consulted for interface behavior, not imported wholesale.

- `getDisplayMonitors()` returns a one-element array; four arguments define an intersection rectangle, with an empty array outside the virtual screen.
- `getMonitorInfo()` returns the primary virtual monitor; existing window, point and rectangular queries use its area and the nearest-monitor flag. Returned monitor dictionaries contain name, primary, monitor, work; enumeration also contains intersect. Rectangles are x/y/w/h. A request outside the monitor without nearest selection leaves a void result.
- `getSystemMetrics` supports CXSCREEN, CYSCREEN, CXVIRTUALSCREEN, CYVIRTUALSCREEN, XVIRTUALSCREEN, YVIRTUALSCREEN, CXFULLSCREEN, CYFULLSCREEN, CMONITORS. Other keys return an argument error, not fabricated values. The direct System.metrics Windows constant dictionary and additional hardware metrics are not implemented.
- Preserve the existing KiriKit cursor implementation and non-Shiori code path. No changes to rendering size, actual iPhone resolution, game data, saves, any protection mechanism or dependencies.
- Uses the virtual game desktop, not physical iPhone monitor information. The virtual monitor name is a synthetic label, not a Windows device.

## Linux preflight
```sh
tmp="$(mktemp -d)"
c++ -std=c++17 -Wall -Wextra -Werror scripts/test_screen_metrics.cpp -o "$tmp/test"
"$tmp/test"
rm -rf "$tmp"
```
Passing synthetic tests cover nine supported metrics, unknown keys, alternate screen dimensions, edge and out-of-screen points, nearest selection, rectangle clipping, invalid bounds and overflow-safe coordinates. This is pure C++ geometry, not a TJS or iOS runtime test.

After the existing KiriKit fetch process applies its pinned krkr2 patch, stage the candidate as follows before a future engine compile:
```sh
python3 scripts/fix_screen_metrics.py engine/Vendor/krkr2 --check
python3 scripts/fix_screen_metrics.py engine/Vendor/krkr2
git -C engine/Vendor/krkr2 diff --check
```
The source transformation was exercised on the exact krkr2 windowEx.cpp with the pinned KiriKit windowEx patch applied. Check mode was nonmutating, apply mode staged the helper, the existing cursor patch remained, and a repeated patch was rejected. Full TJS adapter compilation and device behavior remain unverified. As with the startup selector, integrate this invocation into the next public engine build workflow only when ready; existing workflows do not apply this candidate automatically.

Source references:
- [krkr2 pinned windowEx](https://github.com/2468785842/krkr2/blob/3ac366c439a142f1712ed3059cb80184cb102dbf/cpp/plugins/windowEx.cpp)
- [krkr2 pinned screen interface](https://github.com/2468785842/krkr2/blob/3ac366c439a142f1712ed3059cb80184cb102dbf/cpp/core/visual/impl/TVPScreen.h)
- [KiriKit virtual screen implementation](https://github.com/OWCramer/KiriKit/blob/c1393f79f669cbe801c71af08ff6e8ed8ab5e72d/Engine/environ/shiori_platform.mm)
- [wamsoft/windowEx callable contract reference](https://github.com/wamsoft/windowEx/blob/518a5897a1803507de8a4cb92dc08f4f42561180/main.cpp)
- [KiriKit patch preserving cursor](https://github.com/OWCramer/KiriKit/blob/c1393f79f669cbe801c71af08ff6e8ed8ab5e72d/Scripts/krkr2/patches/krkr2/shiori.patch)

New files are MPL-2.0 and retain existing upstream source/license notices. No additional third-party dependency or Windows plug-in code has been imported.
