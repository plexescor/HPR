-- =============================================================================
-- Test Suite: Themes Info (Batch 1)
-- =============================================================================
-- Verifies:
--   HPR.getThemeNames()       Returns array table of available theme name strings.
--   HPR.getCurrentThemeName() Returns active theme name string.
--
-- Expected output (written to output/themesinfo.csv):
--   GetThemeNames,PASSED
--   GetCurrentThemeName,PASSED
-- =============================================================================

HPR.extensionName = "Themes Info"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/themesinfo.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

function init()
    -- 1. getThemeNames
    local names = HPR.getThemeNames()
    local namesOk = (type(names) == "table")
    if namesOk then
        for _, name in ipairs(names) do
            if type(name) ~= "string" then
                namesOk = false
                break
            end
        end
    end
    writeResult("GetThemeNames", namesOk)

    -- 2. getCurrentThemeName
    local current = HPR.getCurrentThemeName()
    writeResult("GetCurrentThemeName", type(current) == "string")

    return 1000
end
