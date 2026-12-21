# HPR Lua Extension API — Test Coverage

> Auto-derived from [`extensionAPI.cpp`](../src/extension/extensionAPI.cpp).
> Update this document whenever a new suite is added or a new API is registered.

## Summary

| Metric | Count |
|---|---|
| **Total API surface** | 100 |
| **Covered** | 99 |
| **Uncovered / Skipped** | 1 (`HPR.crash`, intentionally skipped) |
| **Coverage** | 99% (100% of non-crash APIs) |

> **Note:** Lifecycle hooks (`init` / `onTick` / `onExit` / `onAction`) are invoked by the runtime directly and are not part of the 100 registered API functions, but are covered by the `lifecyclehooks` suite.

---

## ✅ Covered APIs

| API | Category | Covered by Suite |
|---|---|---|
| `init()` / `onTick()` / `onExit()` / `onAction()` | Lifecycle hook (runtime) | `lifecyclehooks` |
| `HPR.getLoadedExtensions` | System | `otherextensions` |
| `HPR.unloadExtension` | System | `otherextensions` |
| `HPR.writeCsv` (single-value) | File I/O | `csvio` |
| `HPR.writeCsv` (multi-value `key,v1,v2,...`) | File I/O | `csvio` |
| `HPR.readCsv` (key lookup — scalar) | File I/O | `csvio` |
| `HPR.readCsv` (key lookup — array table) | File I/O | `csvio` |
| `HPR.readCsv` (full-file form) | File I/O | `csvio` |
| `HPR.readCsv` (key not found → `""`) | File I/O | `csvio` |
| `HPR.deleteCsv` | File I/O | `csvio` |
| `HPR.getExtensionDir` | Paths | `csvio` |
| `HPR.getExtensionPath` | Paths | `csvio` |
| `HPR.getCurrentWindow` | Window | `windowbackends` |
| `HPR.getCurrentTitle` | Window | `windowbackends` |
| `HPR.registerBackend` | Window | `windowbackends` |
| `HPR.stopTracking` | Window | `windowbackends` |
| `HPR.startTracking` | Window | `windowbackends` |
| `HPR.startServer` | Networking | `netio` |
| `HPR.httpGet` | Networking | `netio` |
| `HPR.httpPost` | Networking | `netio` |
| `HPR.httpPut` | Networking | `netio` |
| `HPR.httpDelete` | Networking | `netio` |
| `HPR.parseISO8601` | Time | `netio` |
| `HPR.parseJSON` | Serialisation | `netio` |
| `HPR.toJSON` | Serialisation | `netio` |
| `HPR.sleep` | Time | `time` |
| `HPR.convertToDate_DDMMYY` | Time | `time` |
| `HPR.convertToDate_MMYY` | Time | `time` |
| `HPR.convertToTime_HHMMSS_12` | Time | `time` |
| `HPR.formatTime_HHMMSS` | Time | `time` |
| `HPR.parseDate_DDMMYY` | Time | `time` |
| `HPR.parseDate_MMYY` | Time | `time` |
| `HPR.extractMMYY_from_DDMMYY` | Time | `time` |
| `HPR.showUiPopup` | UI | `ui` |
| `HPR.log` | Logger | `logger` |
| `HPR.getLiveTimeLogPerApp` | Live Data | `livedata` |
| `HPR.getLiveTimeLogPerTab` | Live Data | `livedata` |
| `HPR.getLiveTimeLogPerProject` | Live Data | `livedata` |
| `HPR.getProductivityScores`    | Live Data | `livedata` |
| `HPR.getProductivityScores_Hourly`    | Live Data | `livedata` |
| `HPR.runSystemCommand` | Process | `process` |
| `HPR.getPid` | Process | `process` |
| `HPR.killPid` | Process | `process` |
| `HPR.getTime_MS` | Time | `time` |
| `HPR.setLegacyAPISuffix` | System | `dynamicconfig` |
| `HPR.setUseHPRTablePrefix` | System | `dynamicconfig` |
| `HPR.setVersionSupport` | System | `dynamicconfig` |
| `HPR.amICompatible` | System | `dynamicconfig` |
| `HPR.getHPRVersion` | System | `dynamicconfig` |
| `HPR.getExtensionAbsoluteDir` | Paths | `systeminfo` |
| `HPR.getOsName` | System | `systeminfo` |
| `HPR.getEnvironmentName` | System | `systeminfo` |
| `HPR.getSystemConfig` | Config | `systeminfo` |
| `HPR.setLimit` | Limits | `limitsgoals` |
| `HPR.getLimit` | Limits | `limitsgoals` |
| `HPR.setGoal` | Goals | `limitsgoals` |
| `HPR.getGoal` | Goals | `limitsgoals` |
| `HPR.getThemeNames` | System | `themesinfo` |
| `HPR.getCurrentThemeName` | System | `themesinfo` |
| `HPR.connect` | Events | `events` |
| `HPR.emit` | Events | `events` |
| `HPR.disconnect` | Events | `events` |
| `HPR.getAlias` | Aliases | `aliases` |
| `HPR.getAlias_Tab` | Aliases | `aliases` |
| `HPR.getAlias_Project` | Aliases | `aliases` |
| `HPR.getReverseAlias` | Aliases | `aliases` |
| `HPR.getReverseAlias_Tab` | Aliases | `aliases` |
| `HPR.getReverseAlias_Project` | Aliases | `aliases` |
| `HPR.getDbPathForDate` | Database | `dbpaths` |
| `HPR.dbExecute` | Database | `database` |
| `HPR.dbQuery` | Database | `database` |
| `HPR.dbQueryPath` | Database | `database` |
| `HPR.dbQueryNumber` | Database | `database` |
| `HPR.dbQueryRange` | Database | `database` |
| `HPR.getLoadedHistDbPath` | Database | `database` |
| `HPR.dbQueryHistorical` | Database | `database` |
| `HPR.generateInsights` | Analytics | `analytics` |
| `HPR.getMostUsed` | Analytics | `analytics` |
| `HPR.getTotalTrackedTime` | Analytics | `analytics` |
| `HPR.getSwitchCount` | Analytics | `analytics` |
| `HPR.getMostSwitchedFrom` | Analytics | `analytics` |
| `HPR.getMostSwitchedTo` | Analytics | `analytics` |
| `HPR.getMostFocusedSession` | Analytics | `analytics` |
| `HPR.getMostProductiveHour` | Analytics | `analytics` |
| `HPR.getEscapePattern` | Analytics | `analytics` |
| `HPR.getReturnRate` | Analytics | `analytics` |
| `HPR.getAvgFocusSession` | Analytics | `analytics` |
| `HPR.getMostDistractedDay` | Analytics | `analytics` |
| `HPR.getProductiveDaysThisWeek` | Analytics | `analytics` |
| `HPR.getScreenTimeVsAverage` | Analytics | `analytics` |
| `HPR.getFocusDipHour` | Analytics | `analytics` |
| `HPR.getDeepWorkRelativeNoon_Random` | Analytics | `analytics` |
| `HPR.getWeekendVsWeekday` | Analytics | `analytics` |
| `HPR.showNotification` | UI | `ui_extra` |
| `HPR.hideUi` | UI | `ui_extra` |
| `HPR.showUi` | UI | `ui_extra` |
| `HPR.setUiProperty` | UI | `ui_extra` |
| `HPR.setUiImage` | UI | `ui_extra` |
| `HPR.registerUiCallback` | UI | `ui_extra` |
| `HPR.reloadMyself` | System | `lifecycle_mgmt` |
| `HPR.reloadExtension` | System | `lifecycle_mgmt` |
| `HPR.refreshExtensions` | System | `lifecycle_mgmt` |
| `HPR.applyTheme` | System | `lifecycle_mgmt` |
| `HPR.quitUi` | UI | `lifecycle_mgmt` |

> **Note:** `getExtensionDir` and `getExtensionPath` share the same implementation; covering one implicitly covers the other.

---

## ⏭️ Intentionally Skipped APIs

| API | Category | Reason |
|---|---|---|
| `HPR.crash` | Debug | Intentionally skipped — immediately terminates the HPR process with exit code `0` (`_exit(0)` / `TerminateProcess`) |
