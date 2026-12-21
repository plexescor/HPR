-- =============================================================================
-- Test Suite: Database (Batch 3)
-- =============================================================================
-- Verifies:
--   HPR.dbExecute(sql, params?)
--   HPR.dbQuery(sql, params?)
--   HPR.dbQueryPath(dbPath, sql, params?)
--   HPR.dbQueryNumber(days, mode, sql, params?)
--   HPR.dbQueryRange(dateFrom, dateTo, mode, sql, params?)
--   HPR.getLoadedHistDbPath()
--   HPR.dbQueryHistorical(sql, params?)
--
-- Expected output (written to output/database.csv):
--   DbExecute,PASSED
--   DbQuery,PASSED
--   DbQueryPath,PASSED
--   DbQueryNumber,PASSED
--   DbQueryRange,PASSED
--   GetLoadedHistDbPath,PASSED
--   DbQueryHistorical,PASSED
-- =============================================================================

HPR.extensionName = "Database"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/database.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

local function isSequence(v)
    return type(v) == "table" or type(v) == "userdata"
end

function init()
    print("[database] init() started")

    -- Give DatabaseManager writer thread a moment to open today's DB
    HPR.sleep(500)

    -- 1 & 2. dbExecute + dbQuery using a temporary table (dropped afterwards)
    HPR.dbExecute("CREATE TABLE IF NOT EXISTS __hpr_test_kv (k TEXT UNIQUE, v TEXT)")
    HPR.dbExecute("INSERT OR REPLACE INTO __hpr_test_kv (k, v) VALUES (?, ?)", { "hello", "world" })

    local rows = nil
    local execOk = false
    -- db-flush-interval defaults to 10000ms, so poll up to 12.5s
    for attempt = 1, 50 do
        HPR.sleep(250)
        rows = HPR.dbQuery("SELECT k, v FROM __hpr_test_kv WHERE k = ?", { "hello" })
        if isSequence(rows) and #rows >= 1 and rows[1].k == "hello" and rows[1].v == "world" then
            execOk = true
            break
        end
    end
    print("[database] dbQuery type=" .. type(rows) .. " count=" .. tostring(isSequence(rows) and #rows or "n/a"))
    if execOk then
        print("[database] row[1] = " .. tostring(rows[1].k) .. " -> " .. tostring(rows[1].v))
    end
    writeResult("DbExecute", execOk)
    writeResult("DbQuery", execOk)

    -- Cleanup temp table
    HPR.dbExecute("DROP TABLE IF EXISTS __hpr_test_kv")

    -- 3. dbQueryPath against today's DB file
    local today = HPR.convertToDate_DDMMYY(HPR.getTime_MS())
    local todayPath = HPR.getDbPathForDate(today)
    print("[database] todayPath = " .. tostring(todayPath))
    local pathRows = HPR.dbQueryPath(todayPath, "SELECT name FROM sqlite_master WHERE type='table'")
    print("[database] dbQueryPath type=" .. type(pathRows) .. " count=" .. tostring(isSequence(pathRows) and #pathRows or "n/a"))
    writeResult("DbQueryPath", isSequence(pathRows))

    -- 4. dbQueryNumber (last 3 days)
    local numRows = HPR.dbQueryNumber(3, "daily", "SELECT name FROM app_usage LIMIT 5")
    print("[database] dbQueryNumber type=" .. type(numRows) .. " count=" .. tostring(isSequence(numRows) and #numRows or "n/a"))
    writeResult("DbQueryNumber", isSequence(numRows))

    -- 5. dbQueryRange (today..today)
    local rangeRows = HPR.dbQueryRange(today, today, "daily", "SELECT name FROM app_usage LIMIT 5")
    print("[database] dbQueryRange type=" .. type(rangeRows) .. " count=" .. tostring(isSequence(rangeRows) and #rangeRows or "n/a"))
    writeResult("DbQueryRange", isSequence(rangeRows))

    -- 6. getLoadedHistDbPath
    local histPath = HPR.getLoadedHistDbPath()
    print("[database] histPath = '" .. tostring(histPath) .. "'")
    writeResult("GetLoadedHistDbPath", type(histPath) == "string")

    -- 7. dbQueryHistorical
    local histRows = HPR.dbQueryHistorical("SELECT name FROM app_usage LIMIT 5")
    print("[database] dbQueryHistorical type=" .. type(histRows) .. " count=" .. tostring(isSequence(histRows) and #histRows or "n/a"))
    writeResult("DbQueryHistorical", isSequence(histRows))

    return 1000
end
