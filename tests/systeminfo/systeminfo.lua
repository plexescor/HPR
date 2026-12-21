-- =============================================================================
-- Test Suite: System Info & Paths (Batch 1)
-- =============================================================================
-- Verifies:
--   HPR.getExtensionAbsoluteDir()  Absolute directory path with trailing slash.
--   HPR.getOsName()                "Linux", "Windows", or "Apple".
--   HPR.getEnvironmentName()       $XDG_CURRENT_DESKTOP on Linux; "" on Windows.
--   HPR.getSystemConfig(key)       Reads config.csv string value ("" if missing).
--
-- Expected output (written to output/systeminfo.csv):
--   GetExtensionAbsoluteDir,PASSED
--   GetOsName,PASSED
--   GetEnvironmentName,PASSED
--   GetSystemConfig,PASSED
-- =============================================================================

HPR.extensionName = "System Info"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/systeminfo.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

local function trim(s)
    return (s:gsub("^%s+", ""):gsub("%s+$", ""))
end

function init()
    -- 1. getExtensionAbsoluteDir
    local absDir = HPR.getExtensionAbsoluteDir()
    local relDir = HPR.getExtensionDir()
    local osName = HPR.getOsName()
    local isWin = (osName == "Windows")
    local absOk = type(absDir) == "string" and #absDir > 0
    if absOk then
        local sep = isWin and "\\" or "/"
        absOk = absDir:sub(-1) == sep
        if absOk and not isWin then
            absOk = absDir:sub(1, 1) == "/"
        end
        if absOk and type(relDir) == "string" and #relDir > 0 then
            absOk = absDir:sub(-#relDir) == relDir
        end
    end
    writeResult("GetExtensionAbsoluteDir", absOk)

    -- 2. getOsName
    local osOk = (osName == "Linux" or osName == "Windows" or osName == "Apple")
    if osOk and osName == "Linux" then
        local uname = HPR.runSystemCommand("uname -s")
        osOk = type(uname) == "string" and string.find(uname, "Linux", 1, true) ~= nil
    end
    writeResult("GetOsName", osOk)

    -- 3. getEnvironmentName
    local envName = HPR.getEnvironmentName()
    local envOk = type(envName) == "string"
    if envOk and osName == "Linux" then
        local expected = trim(HPR.runSystemCommand("echo $XDG_CURRENT_DESKTOP") or "")
        envOk = (envName == expected)
    end
    writeResult("GetEnvironmentName", envOk)

    -- 4. getSystemConfig
    local missingVal = HPR.getSystemConfig("__hpr_nonexistent_test_key__")
    local backendVal = HPR.getSystemConfig("rendering-backend")
    local cfgOk = (type(missingVal) == "string" and missingVal == "" and type(backendVal) == "string")
    writeResult("GetSystemConfig", cfgOk)

    return 1000
end
