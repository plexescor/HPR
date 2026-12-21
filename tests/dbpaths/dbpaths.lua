-- =============================================================================
-- Test Suite: DB Paths (Batch 2)
-- =============================================================================
-- Verifies:
--   HPR.getDbPathForDate(date)  Resolves <HPR_DB>/<MM-YY>/<DD-MM-YY>.db path.
--
-- Expected output (written to output/dbpaths.csv):
--   GetDbPathForDate,PASSED
-- =============================================================================

HPR.extensionName = "DB Paths"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/dbpaths.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

function init()
    local dbPath = HPR.getDbPathForDate("20-12-26")
    local ok = type(dbPath) == "string" and #dbPath > 0
    if ok then
        local normalized = dbPath:gsub("\\", "/")
        ok = normalized:sub(-17) == "12-26/20-12-26.db"
    end
    writeResult("GetDbPathForDate", ok)
    return 1000
end
