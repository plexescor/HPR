-- =============================================================================
-- Test Suite: Event Bus (Batch 2)
-- =============================================================================
-- Verifies:
--   HPR.connect(eventName, callback) -> connectionId
--   HPR.emit(eventName, data?)
--   HPR.disconnect(eventName, connectionId)
--
-- Expected output (written to output/events.csv):
--   Connect,PASSED
--   Emit,PASSED
--   Disconnect,PASSED
-- =============================================================================

HPR.extensionName = "Events"
HPR.authorName = "Plexescor"
HPR.versionSupport = { "0.9.15", "0.9.16", "0.9.17" }

local eventName = "__HPR_TEST_EVENT__"
local subId = nil
local callCount = 0
local lastPayload = nil
local tickPhase = 0

local function writeResult(key, ok)
    print("[" .. HPR.extensionName .. "] " .. key .. " -> " .. (ok and "PASSED" or "FAILED"))
    local out = HPR.getExtensionDir() .. "output/events.csv"
    HPR.writeCsv(out, key, ok and "PASSED" or "FAILED")
end

function init()
    subId = HPR.connect(eventName, function(data)
        callCount = callCount + 1
        lastPayload = data
    end)

    writeResult("Connect", type(subId) == "number")

    -- Emit once; EventHub queues it and dispatches right before onTick
    HPR.emit(eventName, { msg = "hello", n = 42 })
    return 250
end

function onTick(deltaMs)
    tickPhase = tickPhase + 1

    if tickPhase == 1 then
        local emitOk = (callCount == 1 and type(lastPayload) == "table"
            and lastPayload.msg == "hello" and lastPayload.n == 42)
        writeResult("Emit", emitOk)

        -- Disconnect and emit again; callback must NOT fire on next tick
        if type(subId) == "number" then
            HPR.disconnect(eventName, subId)
        end
        HPR.emit(eventName, { msg = "after_disconnect", n = 99 })
    elseif tickPhase == 2 then
        writeResult("Disconnect", callCount == 1)
    end
end
