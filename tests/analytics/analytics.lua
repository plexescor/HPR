-- =============================================================================
-- Test Suite: Analytics (Batch 3 + Batch 4)
-- =============================================================================
-- Verifies PatternAnalyzer insight generation and getters after waiting 15s
-- so the DB flush and tracking data have settled:
--   HPR.generateInsights()
--   HPR.getMostUsed()
--   HPR.getTotalTrackedTime()
--   HPR.getSwitchCount()
--   HPR.getMostSwitchedFrom()
--   HPR.getMostSwitchedTo()
--   HPR.getMostFocusedSession()
--   HPR.getMostProductiveHour()
--   HPR.getEscapePattern()
--   HPR.getReturnRate()
--   HPR.getAvgFocusSession()
--   HPR.getMostDistractedDay()
--   HPR.getProductiveDaysThisWeek()
--   HPR.getScreenTimeVsAverage()
--   HPR.getFocusDipHour()
--   HPR.getDeepWorkRelativeNoon_Random()
--   HPR.getWeekendVsWeekday()
--
-- Expected output (written to output/analytics.csv):
--   GenerateInsights,PASSED
--   GetMostUsed,PASSED
--   GetTotalTrackedTime,PASSED
--   GetSwitchCount,PASSED
--   GetMostSwitchedFrom,PASSED
--   GetMostSwitchedTo,PASSED
--   GetMostFocusedSession,PASSED
--   GetMostProductiveHour,PASSED
--   GetEscapePattern,PASSED
--   GetReturnRate,PASSED
--   GetAvgFocusSession,PASSED
--   GetMostDistractedDay,PASSED
--   GetProductiveDaysThisWeek,PASSED
--   GetScreenTimeVsAverage,PASSED
--   GetFocusDipHour,PASSED
--   GetDeepWorkRelativeNoon_Random,PASSED
--   GetWeekendVsWeekday,PASSED
-- =============================================================================

HPR.extensionName = "Analytics"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/analytics.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

local function checkInsight(key, fn)
    local val = fn()
    print("[analytics] " .. key .. " = '" .. tostring(val) .. "'")
    writeResult(key, type(val) == "string")
end

function init()
    print("[analytics] init() started — sleeping 15000ms before running insights")
    HPR.sleep(15000)

    local ok = pcall(function()
        HPR.generateInsights()
    end)
    writeResult("GenerateInsights", ok)

    checkInsight("GetMostUsed", HPR.getMostUsed)
    checkInsight("GetTotalTrackedTime", HPR.getTotalTrackedTime)
    checkInsight("GetSwitchCount", HPR.getSwitchCount)
    checkInsight("GetMostSwitchedFrom", HPR.getMostSwitchedFrom)
    checkInsight("GetMostSwitchedTo", HPR.getMostSwitchedTo)
    checkInsight("GetMostFocusedSession", HPR.getMostFocusedSession)
    checkInsight("GetMostProductiveHour", HPR.getMostProductiveHour)
    checkInsight("GetEscapePattern", HPR.getEscapePattern)
    checkInsight("GetReturnRate", HPR.getReturnRate)
    checkInsight("GetAvgFocusSession", HPR.getAvgFocusSession)
    checkInsight("GetMostDistractedDay", HPR.getMostDistractedDay)
    checkInsight("GetProductiveDaysThisWeek", HPR.getProductiveDaysThisWeek)
    checkInsight("GetScreenTimeVsAverage", HPR.getScreenTimeVsAverage)
    checkInsight("GetFocusDipHour", HPR.getFocusDipHour)
    checkInsight("GetDeepWorkRelativeNoon_Random", HPR.getDeepWorkRelativeNoon_Random)
    checkInsight("GetWeekendVsWeekday", HPR.getWeekendVsWeekday)

    return 1000
end
