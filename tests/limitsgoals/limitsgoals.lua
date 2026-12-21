-- =============================================================================
-- Test Suite: Limits & Goals (Batch 1)
-- =============================================================================
-- Verifies:
--   HPR.getLimit(name)          Returns minutes or -1 if unset.
--   HPR.setLimit(name, minutes) Sets/updates/erases (<= 0) limit in minutes.
--   HPR.getGoal(name)           Returns minutes or -1 if unset.
--   HPR.setGoal(name, minutes)  Sets/updates/erases (<= 0) goal in minutes.
--
-- Expected output (written to output/limitsgoals.csv):
--   GetLimit_Unset,PASSED
--   SetLimit,PASSED
--   GetLimit_Set,PASSED
--   GetGoal_Unset,PASSED
--   SetGoal,PASSED
--   GetGoal_Set,PASSED
-- =============================================================================

HPR.extensionName = "Limits And Goals"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/limitsgoals.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

function init()
    -- Wait for AppState::limitsManager to finish initializing after ext.run()
    HPR.sleep(500)

    local testApp = "__hpr_test_app__"

    -- Ensure clean starting state
    HPR.setLimit(testApp, 0)
    HPR.setGoal(testApp, 0)

    -- 1. getLimit unset -> -1
    local unsetLimit = HPR.getLimit(testApp)
    writeResult("GetLimit_Unset", unsetLimit == -1)

    -- 2. setLimit + update + getLimit
    HPR.setLimit(testApp, 42)
    local limit1 = HPR.getLimit(testApp)
    HPR.setLimit(testApp, 15)
    local limit2 = HPR.getLimit(testApp)
    writeResult("SetLimit", limit1 == 42 and limit2 == 15)
    writeResult("GetLimit_Set", type(limit2) == "number" and limit2 == 15)

    -- Cleanup limit
    HPR.setLimit(testApp, 0)

    -- 3. getGoal unset -> -1
    local unsetGoal = HPR.getGoal(testApp)
    writeResult("GetGoal_Unset", unsetGoal == -1)

    -- 4. setGoal + update + getGoal
    HPR.setGoal(testApp, 60)
    local goal1 = HPR.getGoal(testApp)
    HPR.setGoal(testApp, 25)
    local goal2 = HPR.getGoal(testApp)
    writeResult("SetGoal", goal1 == 60 and goal2 == 25)
    writeResult("GetGoal_Set", type(goal2) == "number" and goal2 == 25)

    -- Cleanup goal
    HPR.setGoal(testApp, 0)

    return 1000
end
