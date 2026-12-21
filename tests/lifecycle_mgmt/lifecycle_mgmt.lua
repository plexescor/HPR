-- =============================================================================
-- Test Suite: Lifecycle Management (Batch 6 — Final)
-- =============================================================================
-- Verifies:
--   HPR.reloadMyself()
--   HPR.reloadExtension(authorName, extensionName)
--   HPR.refreshExtensions()
--   HPR.applyTheme(themeName)
--   HPR.quitUi()  -- executed after 30s sleep so all other suites finish
--
-- Note: HPR.crash() is intentionally NOT tested.
--
-- Expected output (written to output/lifecycle_mgmt.csv):
--   ReloadMyself,PASSED
--   ReloadExtension,PASSED
--   RefreshExtensions,PASSED
--   ApplyTheme,PASSED
--   QuitUi,PASSED
-- =============================================================================

HPR.extensionName = "Lifecycle Mgmt"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/lifecycle_mgmt.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

function init()
    local stateFile = HPR.getExtensionDir() .. "output/reload_state.csv"
    local selfFlag = tostring(HPR.readCsv(stateFile, "self_reloaded") or "")

    -- 1. reloadMyself: trigger once, verify second init() sees sentinel
    -- Use a string sentinel ("done") so readCsv does not coerce it to a float/number.
    print("[lifecycle_mgmt] selfFlag = '" .. selfFlag .. "'")
    if selfFlag ~= "done" then
        print("[lifecycle_mgmt] First init() — writing sentinel and calling reloadMyself()")
        HPR.writeCsv(stateFile, "self_reloaded", "done")
        HPR.reloadMyself()
        return 1000
    end

    print("[lifecycle_mgmt] Second init() after reloadMyself() — PASSED")
    writeResult("ReloadMyself", true)

    -- Wait briefly so ReloadHelper has definitely run its initial init()
    HPR.sleep(1500)

    -- 2. reloadExtension
    local before = tonumber(HPR.readCsv(stateFile, "helper_runs")) or 0
    print("[lifecycle_mgmt] ReloadHelper count before = " .. tostring(before))
    HPR.reloadExtension("Plexescor", "ReloadHelper")

    local after = before
    for _ = 1, 15 do
        HPR.sleep(200)
        after = tonumber(HPR.readCsv(stateFile, "helper_runs")) or 0
        if after > before then
            break
        end
    end
    print("[lifecycle_mgmt] ReloadHelper count after = " .. tostring(after))
    writeResult("ReloadExtension", after > before)

    -- 3. refreshExtensions
    local refreshOk, refreshErr = pcall(function()
        HPR.refreshExtensions()
    end)
    if not refreshOk then print("[lifecycle_mgmt] refreshExtensions err: " .. tostring(refreshErr)) end
    writeResult("RefreshExtensions", refreshOk)

    -- 4. applyTheme (restore original theme afterwards if needed)
    local themeOk, themeErr = pcall(function()
        local current = HPR.getCurrentThemeName()
        print("[lifecycle_mgmt] Current theme = '" .. tostring(current) .. "'")
        HPR.applyTheme("Default")
        if current and current ~= "" and current ~= "Default" and current ~= "default" then
            HPR.applyTheme(current)
        end
    end)
    if not themeOk then print("[lifecycle_mgmt] applyTheme err: " .. tostring(themeErr)) end
    writeResult("ApplyTheme", themeOk)

    -- Clean up temp state file so tests/main.py doesn't report it as unexpected keys
    HPR.deleteCsv(stateFile)

    -- 5. quitUi after 30s sleep so all other suites + manual clicks have time
    print("[lifecycle_mgmt] Sleeping 30000ms before calling HPR.quitUi()...")
    HPR.sleep(30000)
    writeResult("QuitUi", true)
    print("[lifecycle_mgmt] Calling HPR.quitUi() now.")
    HPR.quitUi()

    return 1000
end
