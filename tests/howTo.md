# Running the HPR Extension Tests

Run the test runner from `build/` (or anywhere):

```bash
python3 tests/main.py
```

Select a specific suite or `0` to run all suites. Most tests run completely automatically. When running all suites, `lifecycle_mgmt` will **automatically quit HPR cleanly after ~30 seconds** (giving `database`, `analytics`, and manual interactions time to finish). If you run a single suite without `lifecycle_mgmt`, close HPR normally (e.g., via the tray Quit button or `Ctrl+C`) so `onExit()` hooks run cleanly.

Full output (including `print()` logs from every suite) is streamed live to the terminal and saved to `tests/logs/HH-MM-SS:DD-MM-YY.log`.

## Before You Start

- **Enable custom backends** in HPR Settings — required for the `windowbackends` (`RegisterBackend`) test to pass.

## Manual Interactions Required (4 tests)

Almost every test is automatic, except for these four:

1. **`lifecyclehooks` (`Action`)** — Open the **Extensions** view and click the **ACTION** button on the `lifecyclehooks` extension.
2. **`ui` (`ShowUIPopup`)** — Click either **YES** or **NO** on the popup that appears on screen (both count as `PASSED`).
3. **`livedata` (`GetProductivityScores`)** — Navigate to the **Insights** page shortly after HPR launches (within ~15 seconds) so productivity scores are loaded.
4. **`ui_extra` (`SetUiImage`)** — Open the **Misc Image** panel and check that you can see a sharp **640×480 (480p) pink heart**; if it's visible, go to **Extensions** and click the **ACTION** button on **`UI Extra`**.
