-- =============================================================================
-- Helper Extension for tests/lifecycle_mgmt/lifecycle_mgmt.lua
-- =============================================================================
-- Increments helper_runs in output/reload_state.csv each time init() runs so
-- lifecycle_mgmt can verify HPR.reloadExtension("Plexescor", "ReloadHelper").
-- =============================================================================

HPR.extensionName = "ReloadHelper"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

function init()
    local stateFile = HPR.getExtensionDir() .. "output/reload_state.csv"
    local raw = HPR.readCsv(stateFile, "helper_runs")
    local count = tonumber(raw) or 0
    count = count + 1
    HPR.writeCsv(stateFile, "helper_runs", tostring(count))
    print("[ReloadHelper] init() run count = " .. tostring(count))
    return 1000
end
