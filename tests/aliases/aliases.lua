-- =============================================================================
-- Test Suite: Aliases (Batch 2)
-- =============================================================================
-- Verifies:
--   HPR.getAlias(command)
--   HPR.getAlias_Tab(command)
--   HPR.getAlias_Project(command)
--   HPR.getReverseAlias(aliasName)
--   HPR.getReverseAlias_Tab(aliasName)
--   HPR.getReverseAlias_Project(aliasName)
--
-- Expected output (written to output/aliases.csv):
--   GetAlias,PASSED
--   GetAlias_Tab,PASSED
--   GetAlias_Project,PASSED
--   GetReverseAlias,PASSED
--   GetReverseAlias_Tab,PASSED
--   GetReverseAlias_Project,PASSED
-- =============================================================================

HPR.extensionName = "Aliases"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/aliases.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

function init()
    local unknown = "__hpr_unknown_alias_test__"

    local appAlias = HPR.getAlias(unknown)
    local tabAlias = HPR.getAlias_Tab(unknown)
    local projAlias = HPR.getAlias_Project(unknown)

    writeResult("GetAlias", type(appAlias) == "string" and #appAlias > 0)
    writeResult("GetAlias_Tab", type(tabAlias) == "string" and #tabAlias > 0)
    writeResult("GetAlias_Project", type(projAlias) == "string" and #projAlias > 0)

    local revApp = HPR.getReverseAlias(unknown)
    local revTab = HPR.getReverseAlias_Tab(unknown)
    local revProj = HPR.getReverseAlias_Project(unknown)

    writeResult("GetReverseAlias", type(revApp) == "string" and #revApp > 0)
    writeResult("GetReverseAlias_Tab", type(revTab) == "string" and #revTab > 0)
    writeResult("GetReverseAlias_Project", type(revProj) == "string" and #revProj > 0)

    return 1000
end
