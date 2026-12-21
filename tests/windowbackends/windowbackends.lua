-- =============================================================================
-- Test Suite: Window Backends
-- =============================================================================
-- Verifies custom window backend registration and window queries:
--
--   HPR.getCurrentWindow()   Returns active window process name.
--   HPR.getCurrentTitle()    Returns active window title bar text.
--   HPR.registerBackend(...) Registers a custom Lua window backend.
--   HPR.stopTracking()       Stops HPR window tracking backend
--   HPR.startTracking()      Resumes HPR window tracking backend
--
-- Expected output (written to output/windowbackends.csv):
--   GetCurrentWindow,PASSED
--   GetCurrentTitle,PASSED
--   RegisterBackend,PASSED
--   StopTracking,PASSED
--   StartTracking,PASSED
--
-- How to run:
--   python tests/main.py  ->  select "windowbackends" suite, then close HPR.
-- =============================================================================

HPR.extensionName = "WindowBackend"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.7", "0.9.8" }

function init()
    print("[windowbackends] init() started")
    HPR.sleep(3000) -- wait till our friend starts up

    local name = HPR.getCurrentWindow()
    local title = HPR.getCurrentTitle()

    if (name ~= nil and title ~= nil) then
        print("[windowbackends] GetCurrentWindow -> PASSED")
        HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "GetCurrentWindow", "PASSED")
        print("[windowbackends] GetCurrentTitle -> PASSED")
        HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "GetCurrentTitle", "PASSED")

        if (name == "custom_name" and title == "custom_title") then
            print("[windowbackends] RegisterBackend -> PASSED")
            HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "RegisterBackend", "PASSED")
        else
            print("[windowbackends] RegisterBackend -> FAILED")
            HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "RegisterBackend", "FAILED")
        end
    else
        print("[windowbackends] GetCurrentWindow -> FAILED")
        HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "GetCurrentWindow", "FAILED")
        print("[windowbackends] GetCurrentTitle -> FAILED")
        HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "GetCurrentTitle", "FAILED")
    end


    HPR.stopTracking()
    name = HPR.getCurrentWindow()

    if (name == "AFK") then
        print("[windowbackends] StopTracking -> PASSED")
        HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "StopTracking", "PASSED")
    else
        print("[windowbackends] StopTracking -> FAILED")
        HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "StopTracking", "FAILED")
    end

    HPR.startTracking()

    HPR.sleep(1000)
    name = HPR.getCurrentWindow()

    if (name ~= "AFK") then
        print("[windowbackends] StartTracking -> PASSED")
        HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "StartTracking", "PASSED")
    else
        print("[windowbackends] StartTracking -> FAILED")
        HPR.writeCsv(HPR.getExtensionDir() .. "output/windowbackends.csv", "StartTracking", "FAILED")
    end
end --1second tick

function onTick(delta)
    

end

function onExit()
    
end