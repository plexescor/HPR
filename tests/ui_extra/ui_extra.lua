-- =============================================================================
-- Test Suite: UI Extra (Batch 5)
-- =============================================================================
-- Verifies:
--   HPR.showNotification(title, msg)
--   HPR.hideUi()
--   HPR.showUi()
--   HPR.setUiProperty(name, value)
--   HPR.setUiImage("miscImage_S", 640, 480, rgbaBytes)  -- sharp 480p pink heart
--   HPR.registerUiCallback(name, fn)
--
-- Manual verification for SetUiImage:
--   1. Open the Misc Image panel in HPR.
--   2. Confirm a sharp pink heart (640x480) is displayed.
--   3. Go to Extensions and click the ACTION button on "UI Extra".
--
-- Expected output (written to output/ui_extra.csv):
--   ShowNotification,PASSED
--   HideUi,PASSED
--   ShowUi,PASSED
--   SetUiProperty,PASSED
--   SetUiImage,PASSED
--   RegisterUiCallback,PASSED
-- =============================================================================

HPR.extensionName = "UI Extra"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/ui_extra.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

-- Generates a crisp 640x480 RGBA8 buffer containing a sharp pink heart
-- on a dark background using the implicit heart curve: (x^2 + y^2 - 1)^3 - x^2*y^3 <= 0
local function buildPinkHeartRGBA(width, height)
    local pinkPixel = string.char(255, 77, 141, 255)   -- #FF4D8D opaque
    local bgPixel   = string.char(18, 18, 24, 255)     -- dark background opaque
    local rows = {}
    local scale = 1.35

    for py = 0, height - 1 do
        local y = (height / 2 - py) / (height / 2) * scale
        local row = {}
        for px = 0, width - 1 do
            local x = (px - width / 2) / (height / 2) * scale
            local a = x * x + y * y - 1.0
            if (a * a * a - x * x * y * y * y) <= 0.0 then
                row[px + 1] = pinkPixel
            else
                row[px + 1] = bgPixel
            end
        end
        rows[py + 1] = table.concat(row)
    end
    return table.concat(rows)
end

function init()
    print("[ui_extra] init() started")
    HPR.sleep(1000)

    -- 1. showNotification
    local notifOk, notifErr = pcall(function()
        HPR.showNotification("HPR Test", "Notification test from ui_extra")
    end)
    if not notifOk then print("[ui_extra] showNotification err: " .. tostring(notifErr)) end
    writeResult("ShowNotification", notifOk)

    -- 2 & 3. hideUi -> brief pause -> showUi
    local hideOk, hideErr = pcall(function()
        HPR.hideUi()
    end)
    if not hideOk then print("[ui_extra] hideUi err: " .. tostring(hideErr)) end
    writeResult("HideUi", hideOk)

    HPR.sleep(300)

    local showOk, showErr = pcall(function()
        HPR.showUi()
    end)
    if not showOk then print("[ui_extra] showUi err: " .. tostring(showErr)) end
    writeResult("ShowUi", showOk)

    -- 4. setUiProperty (safe no-op when compiled UI is active)
    local propOk, propErr = pcall(function()
        HPR.setUiProperty("__hpr_test_prop__", "ok")
    end)
    if not propOk then print("[ui_extra] setUiProperty err: " .. tostring(propErr)) end
    writeResult("SetUiProperty", propOk)

    -- 5. registerUiCallback (safe no-op when compiled UI is active)
    local cbOk, cbErr = pcall(function()
        HPR.registerUiCallback("__hpr_test_cb__", function()
            print("[ui_extra] __hpr_test_cb__ invoked")
        end)
    end)
    if not cbOk then print("[ui_extra] registerUiCallback err: " .. tostring(cbErr)) end
    writeResult("RegisterUiCallback", cbOk)

    -- 6. setUiImage: push sharp 640x480 pink heart to miscImage_S.
    --    Marked PASSED when the user visually confirms it and clicks ACTION.
    print("[ui_extra] Generating 640x480 pink heart RGBA buffer...")
    local imgOk, imgErr = pcall(function()
        local rgba = buildPinkHeartRGBA(640, 480)
        print("[ui_extra] Pushing 640x480 pink heart (" .. tostring(#rgba) .. " bytes) to miscImage_S")
        HPR.setUiImage("miscImage_S", 640, 480, rgba)
    end)
    if not imgOk then
        print("[ui_extra] setUiImage err: " .. tostring(imgErr))
        writeResult("SetUiImage", false)
    else
        print("[ui_extra] Open Misc Image panel, confirm the pink heart, then click ACTION on 'UI Extra'.")
    end

    return 1000
end

function onAction()
    print("[ui_extra] onAction() clicked — user confirmed pink heart in Misc Image panel")
    writeResult("SetUiImage", true)
end
