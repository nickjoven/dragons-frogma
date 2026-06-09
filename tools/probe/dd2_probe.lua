-- dd2coop discovery probe — REFramework Lua (sdk/re/imgui API confirmed against
-- cursey.github.io/reframework-book).
--
-- PURPOSE: find the exact type/method names dd2coop's engine.cpp needs —
--   * how to reach the local player (Arisen)
--   * its via.Transform (position/rotation getters+setters)
--   * its motion/animation component (current motion id + phase)
--   * the pawn objects (for takeover)
-- It writes everything to reframework/data/dd2coop_probe.json — send me that file.
--
-- INSTALL: drop this file in  <DD2>\reframework\autorun\dd2_probe.lua
-- USE:     be in-game with control of your Arisen, open the REFramework menu ->
--          "Script Generated UI", click "Run scan". Then send the JSON.

local results = { candidates = {}, player = {}, manual = {}, notes = {} }
local status  = "idle — click Run scan while in control of your Arisen"

-- Curated guesses for DD2/RE-Engine manager singletons. Misses are fine — the
-- manual boxes below let you dump any name you see in Object Explorer > Singletons.
local CANDIDATE_SINGLETONS = {
    "app.CharacterManager", "app.PlayerManager", "app.PawnManager",
    "app.HumanManager", "app.GameManager", "app.CameraManager",
    "app.GuiManager", "app.SaveDataManager", "app.CharacterEditManager",
    "app.GimmickManager", "app.AIManager", "app.EnemyManager",
}

-- Method names that likely return the player/pawn/character we want.
local INTERESTING = {
    "player", "arisen", "pawn", "human", "character", "manual",
    "master", "main", "transform", "motion", "get_pos", "get_rot",
}

local function lower(s) return string.lower(s or "") end

local function is_interesting(name)
    local n = lower(name)
    for _, k in ipairs(INTERESTING) do
        if string.find(n, k, 1, true) then return true end
    end
    return false
end

-- Dump a type's methods as "ReturnType name(nparams)" strings. Guarded throughout.
local function dump_type(obj_or_td)
    local out = { type = "?", methods = {}, fields = {}, interesting = {} }
    local td = obj_or_td
    if sdk.is_managed_object and sdk.is_managed_object(obj_or_td) then
        local ok, t = pcall(function() return obj_or_td:get_type_definition() end)
        if ok then td = t end
    end
    if not td then return out end

    pcall(function() out.type = td:get_full_name() end)

    local ok, methods = pcall(function() return td:get_methods() end)
    if ok and methods then
        for _, m in ipairs(methods) do
            local line
            pcall(function()
                local rt = m:get_return_type()
                local rtn = (rt and rt:get_full_name()) or "void"
                line = string.format("%s %s(%d)", rtn, m:get_name(), m:get_num_params())
            end)
            if line then
                out.methods[#out.methods + 1] = line
                if is_interesting(line) then out.interesting[#out.interesting + 1] = line end
            end
        end
    end

    local okf, fields = pcall(function() return td:get_fields() end)
    if okf and fields then
        for _, f in ipairs(fields) do
            pcall(function()
                local ft = f:get_type()
                out.fields[#out.fields + 1] =
                    string.format("%s %s", (ft and ft:get_full_name()) or "?", f:get_name())
            end)
        end
    end
    return out
end

-- Try to reach a Transform from any object (direct, or via its GameObject), and
-- read current position/rotation so we confirm the getters work.
local function probe_transform(obj)
    local t = {}
    local xform
    pcall(function() xform = obj:call("get_Transform") end)
    if not xform then
        pcall(function() xform = obj:call("get_GameObject"):call("get_Transform") end)
    end
    if not xform then t.error = "no get_Transform reachable from this object"; return t end

    t.transform = dump_type(xform)
    pcall(function()
        local p = xform:call("get_Position")
        t.position_sample = string.format("(%s, %s, %s)", tostring(p.x), tostring(p.y), tostring(p.z))
    end)
    pcall(function()
        local r = xform:call("get_Rotation")
        t.rotation_sample = string.format("(%s, %s, %s, %s)",
            tostring(r.x), tostring(r.y), tostring(r.z), tostring(r.w))
    end)
    -- list components so we can spot the motion/animation one
    pcall(function()
        local go = obj:call("get_GameObject") or obj
        local comps = go:call("get_Components")
        if comps then
            t.components = {}
            local n = comps:get_size and comps:get_size() or 0
            for i = 0, n - 1 do
                local c = comps:get_element and comps:get_element(i)
                if c then
                    pcall(function()
                        t.components[#t.components + 1] = c:get_type_definition():get_full_name()
                    end)
                end
            end
        end
    end)
    return t
end

local function scan()
    results = { candidates = {}, player = {}, manual = results and results.manual or {}, notes = {} }

    pcall(function() results.notes.game = reframework:get_game_name() end)

    for _, name in ipairs(CANDIDATE_SINGLETONS) do
        local obj = sdk.get_managed_singleton(name)
        if obj then
            results.candidates[name] = dump_type(obj)
        end
    end

    json.dump_file("dd2coop_probe.json", results)
    local n = 0
    for _ in pairs(results.candidates) do n = n + 1 end
    status = string.format("scan done — %d singletons found. Wrote reframework/data/dd2coop_probe.json", n)
    log.info("[dd2coop_probe] " .. status)
end

-- Resolve a player object from a singleton+method you pick, then dump it +
-- walk its Transform/components. Use this once a candidate dump reveals the
-- right accessor (e.g. app.CharacterManager : get_ManualPlayer).
local function resolve(singleton_name, method_name)
    local obj = sdk.get_managed_singleton(singleton_name)
    if not obj then status = "singleton not found: " .. singleton_name; return end
    local player
    local ok = pcall(function() player = obj:call(method_name) end)
    if not ok or not player then status = "call failed/nil: " .. method_name; return end

    results.player = dump_type(player)
    results.player.transform_probe = probe_transform(player)
    json.dump_file("dd2coop_probe.json", results)
    status = "resolved player via " .. singleton_name .. ":" .. method_name ..
             " — re-wrote dd2coop_probe.json"
    log.info("[dd2coop_probe] " .. status)
end

-- Dump any singleton by name (paste names from Object Explorer > Singletons).
local function dump_singleton(name)
    local obj = sdk.get_managed_singleton(name)
    if not obj then status = "singleton not found: " .. name; return end
    results.manual = results.manual or {}
    results.manual[name] = dump_type(obj)
    json.dump_file("dd2coop_probe.json", results)
    status = "dumped " .. name .. " -> dd2coop_probe.json"
    log.info("[dd2coop_probe] " .. status)
end

-- UI -----------------------------------------------------------------------
local ui_singleton = "app.CharacterManager"
local ui_method    = "get_ManualPlayer"

re.on_draw_ui(function()
    if imgui.tree_node("dd2coop probe") then
        imgui.text(status)

        if imgui.button("Run scan (candidate singletons)") then scan() end

        imgui.text("Dump any singleton by exact name:")
        local changed
        changed, ui_singleton = imgui.input_text("singleton", ui_singleton)
        if imgui.button("Dump singleton") then dump_singleton(ui_singleton) end

        imgui.text("Resolve player from singleton:method (no-arg method):")
        changed, ui_method = imgui.input_text("method", ui_method)
        if imgui.button("Resolve + probe transform") then resolve(ui_singleton, ui_method) end

        imgui.tree_pop()
    end
end)

log.info("[dd2coop_probe] loaded — open Script Generated UI and Run scan")
