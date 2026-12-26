-- Nosee Ink on ViceHook. ViceLuau.asi runs scripts written for VISE, but has no pictures in the game's own sprites, no
-- screens for the phone and no VISE::_CREATE_... calls. This file gives the scripts a `vise` table that has them: what is
-- drawn is kept in a list and goes to nosee_ink.asi, which draws it through ViceHook; objects and people are asked for
-- there too. Everything else is ViceHook's own. Our own code, in the subset shared by Luau and plain Lua.

local real = vise
local NATIVE = { -- by their number in the game: ViceHook knows some under another name
    ["CAMERA::GET_GAMEPLAY_CAM_COORD"] = "0xF467A691A6ACDFDF",
    ["CAMERA::GET_GAMEPLAY_CAM_ROT"] = "0xA7D6A859FDAD2D4A",
    ["CLOCK::GET_CLOCK_HOURS"] = "0x3D4E6E6637D30DF7",
    ["CLOCK::GET_CLOCK_MINUTES"] = "0x47DC2440B1E9DDCE",
    ["ENTITY::CREATE_MODEL_HIDE"] = "0x04C3BBD9F967B74C",
    ["ENTITY::DOES_ENTITY_EXIST"] = "0xD1F0E9882BD42914",
    ["ENTITY::FREEZE_ENTITY_POSITION"] = "0x294E68AB82610485",
    ["ENTITY::GET_ENTITY_COORDS"] = "0x6C660BB25792A0F9",
    ["ENTITY::GET_ENTITY_HEADING"] = "0x91D0AAF83DCF226A",
    ["ENTITY::GET_ENTITY_MODEL"] = "0x6DEF2C9A2589560C",
    ["ENTITY::IS_ENTITY_DEAD"] = "0x18AFB44582A4E077",
    ["ENTITY::REMOVE_MODEL_HIDE"] = "0x8909DEC5C0C7567A",
    ["ENTITY::SET_ENTITY_AS_MISSION_ENTITY"] = "0xF7D1A79123E63D77",
    ["ENTITY::SET_ENTITY_COLLISION"] = "0xF6BAC47309907DF6",
    ["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = "0x53E25C7ADC65CCAE",
    ["ENTITY::SET_ENTITY_HEADING"] = "0xBA3B9AE430D463F9",
    ["ENTITY::SET_ENTITY_INVINCIBLE"] = "0x3BD903475A3C78C9",
    ["ENTITY::SET_ENTITY_VISIBLE"] = "0x37B27ED0E86B4B03",
    ["ENTITY::_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET"] = "0xA3DF0FC3F6E71CA9",
    ["HUD::_SET_NEW_WAYPOINT_AT_COORD"] = "0x43D5F41AED047FF0",
    ["MAP::GET_BLIP_COORDS"] = "0x684259FCDFE3CE68",
    ["MAP::IS_WAYPOINT_ACTIVE"] = "0x3954A11BDFD4E440",
    ["MAP::SET_WAYPOINT_OFF"] = "0xFDF2CBC60573BE17",
    ["MISC::SHOULD_USE_METRIC_MEASUREMENTS"] = "0x45ADEEF5A743238A",
    ["OBJECT::DELETE_OBJECT"] = "0x78DD3D9C6CE6EBD9",
    ["OBJECT::GET_CLOSEST_OBJECT_OF_TYPE"] = "0xB6C9BC961EBC05DD",
    ["OBJECT::SET_OBJECT_TINT_INDEX"] = "0xACDB2FCC68E25FFA",
    ["PAD::DISABLE_CONTROL_ACTION"] = "0xF863094301664992",
    ["PAD::IS_CONTROL_PRESSED"] = "0x6A8DA5B50C5DE432",
    ["PED::CLEAR_PED_WETNESS"] = "0x255BC181638DF889",
    ["PED::DELETE_PED"] = "0x066C9A3A33F10EBF",
    ["PED::GET_CLOSEST_PED"] = "0x58807E9B3CC54789",
    ["PED::GET_PED_RELATIONSHIP_GROUP_HASH"] = "0x9D26A0FB82422FB7",
    ["PED::IS_PED_FLEEING"] = "0xC7E07B7D44331FF4",
    ["PED::IS_PED_IN_ANY_VEHICLE"] = "0xE2DA35F466854298",
    ["PED::IS_PED_IN_COMBAT"] = "0x9959D871B7A60E03",
    ["PED::IS_PED_IN_MELEE_COMBAT"] = "0xE152AEA6B1DF64D3",
    ["PED::IS_PED_USING_ANY_SCENARIO"] = "0x7F07AEBCA854B5CF",
    ["PED::IS_PED_USING_SCENARIO_HASH"] = "0xA837DD93CB2953EE",
    ["PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS"] = "0x9268240B607556B2",
    ["PED::SET_PED_CAN_RAGDOLL"] = "0xA95AB1D54ED7C88F",
    ["PED::SET_PED_COMBAT_ATTRIBUTES"] = "0xF86A1FE660886B8C",
    ["PED::SET_PED_DESIRED_HEADING"] = "0xD557018F55A58131",
    ["PED::SET_PED_FLEE_ATTRIBUTES"] = "0x837128368F5D2EEC",
    ["PED::SET_PED_RELATIONSHIP_GROUP_HASH"] = "0x7D62226D37F58B53",
    ["PED::SET_PED_SHOULD_PLAY_NORMAL_SCENARIO_EXIT"] = "0xB0D524675C56D663",
    ["PLAYER::GET_PLAYER_INDEX"] = "0x26A8372BB81C7A4F",
    ["PLAYER::GET_PLAYER_INTERACTION_TARGET_ENTITY"] = "0x3CD0DB1EC11E0857",
    ["PLAYER::PLAYER_PED_ID"] = "0x6471F11FF69D8A77",
    ["PLAYER::_GET_PARTNER_PED"] = "0xDA47D31E9BE29968",
    ["STREAMING::HAS_MODEL_LOADED"] = "0x622A2E49ED7C4747",
    ["STREAMING::REQUEST_COLLISION_AT_COORD"] = "0x9D5FCC36F5C8DF0E",
    ["STREAMING::REQUEST_MODEL"] = "0x9DB903CF05D701C5",
    ["STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED"] = "0xD742B065B5269106",
    ["TASK::CLEAR_PED_TASKS"] = "0xE9500D321E10C3ED",
    ["TASK::CLEAR_PED_TASKS_IMMEDIATELY"] = "0x834CDF67555CB075",
    ["TASK::IS_PED_EXITING_SCENARIO"] = "0xFF376882F3C34D19",
    ["TASK::TASK_ACHIEVE_HEADING"] = "0x6780E0C26C46C5C8",
    ["TASK::TASK_GO_STRAIGHT_TO_COORD_RELATIVE_TO_ENTITY"] = "0x1FBF2ED19E1C9F48",
    ["TASK::TASK_GO_TO_COORD_ANY_MEANS"] = "0x8705C177A43BB734",
    ["TASK::TASK_START_SCENARIO_AT_POSITION"] = "0xCB50C32EB2E09E03",
    ["TASK::TASK_START_SCENARIO_IN_PLACE_HASH"] = "0xEDD6EAB0ADB4ABC9",
    ["TASK::TASK_WANDER_STANDARD"] = "0xD8B095E444631F88",
}
local OWN_TARGET, PHONE_TARGET = 1, 7 -- our numbers for the phone's own screen and for our picture on it
local PHONE = string.rep("P", 16) -- stands for the phone in the hand
local LONGEST = 24000 -- of one event; ViceHook takes 32 KiB
local me = string.format("%d", math.random(1, 2000000000)) -- tells the lists of our scripts apart

local host = {}
for k, v in pairs(real) do
    if type(v) == "table" then
        local t = {}
        for a, b in pairs(v) do
            t[a] = b
        end
        host[k] = t
    else
        host[k] = v
    end
end

local lists = { { now = {}, sent = "", quiet = 0 }, { now = {}, sent = "", quiet = 0 } } -- the screen and the phone
local target, frame = 0, 0
local lamps = { now = {}, lit = false } -- lights live for one frame: the plugin keeps ours and lights them in every one
local phone = { open = false, tiles = {}, watched = false }
local marks = { n = 0, at = {} }

local function send(what, t)
    t.s = me
    real.events.emit("nosee_ink:vh_" .. what, t)
end

-- Drawing --------------------------------------------------------------------

local function whole(v, most)
    v = math.floor(v * most + 0.5)
    return v
end
local function sprite(key, _, x, y, w, h, turn, r, g, b, a, u1, v1, u2, v2)
    local list = target == 0 and lists[1].now or lists[2].now
    list[#list + 1] = string.format("%s %d %d %d %d %d %d %d %d %d %d", key, whole(x, 20000), whole(y, 20000), whole(w, 20000), whole(h, 20000), whole(turn, 1000),
        ((r * 256 + g) * 256 + b) * 256 + a, whole(u1, 65536), whole(v1, 65536), whole(u2, 65536), whole(v2, 65536))
end
local function light(x, y, z, r, g, b, reach, power)
    lamps.now[#lamps.now + 1] = string.format("%.3f %.3f %.3f %d %d %d %.3f %.3f", x, y, z, r, g, b, reach, power)
end
local function flush(dt)
    if #lamps.now > 0 or lamps.lit then
        lamps.lit = #lamps.now > 0
        send("light", { d = table.concat(lamps.now, "\n") })
        lamps.now = {}
    end
    for i, l in ipairs(lists) do
        local text = table.concat(l.now, "\n")
        l.now = {}
        l.quiet = l.quiet + dt
        if text ~= l.sent then
            l.sent, l.quiet = text, 0
            local of = math.max(1, math.ceil(#text / LONGEST))
            for n = 1, of do
                send("draw", { t = i, i = n, of = of, d = string.sub(text, (n - 1) * LONGEST + 1, n * LONGEST) })
            end
        elseif text ~= "" and l.quiet > 0.5 then -- still here: a list whose script went away is taken off the screen
            l.quiet = 0
            send("live", { t = i })
        end
    end
end

-- Natives --------------------------------------------------------------------

local function yes()
    return true
end
local INSTEAD = {
    ["GRAPHICS::DRAW_LIGHT_WITH_RANGE"] = light,
    ["0x9F47B86CD5A28148"] = sprite, -- _DRAW_SCRIPT_SPRITE_WITH_UV
    ["0x42128CC45D5AE796"] = yes, -- _IS_TEXTURE_IN_DICT
    ["0xE374C7EB303387C6"] = function() end, -- SET_SCRIPT_GFX_DRAW_ORDER
    ["0x030EFF3E882056A7"] = function() -- GET_FRAME_COUNT: every tick is a frame, the list of the last one stays
        return frame
    end,
    ["HUD::SET_TEXT_RENDER_ID"] = function(id)
        target = id
    end,
    ["GRAPHICS::_ALLOCATE_RENDER_TARGET"] = function()
        return PHONE_TARGET
    end,
    ["GRAPHICS::_DEALLOCATE_RENDER_TARGET"] = function() end,
    ["GRAPHICS::_UPDATE_RENDER_TARGET_ON_ENTITY"] = function(_, _, id)
        send("show", { on = id == PHONE_TARGET })
        return 1
    end,
    ["HUD::_GET_ENTITY_RENDER_TARGET_ID"] = function()
        return OWN_TARGET
    end,
    ["MOBILE::_GET_MOBILE_PHONE_MODEL_FOR_PED"] = function()
        return "0x1"
    end,
    ["ENTITY::_GET_ENTITY_ATTACHED_TO_PED_RIGHT_HAND"] = function()
        return PHONE
    end,
    ["0x40E921D099D2C9B5"] = yes, -- BLIP_ADD_MODIFIER: our marks have numbers of their own, the plugin colours them
    ["VISE::_CREATE_OBJECT"] = function(model, x, y, z)
        send("new", { k = "object", m = model, x = x, y = y, z = z, h = 0 })
        return 1
    end,
    ["VISE::_CREATE_PED"] = function(model, x, y, z, heading)
        send("new", { k = "ped", m = model, x = x, y = y, z = z, h = heading })
        return 1
    end,
}
local call = real.native.call
function host.native.call(name, sig, ...)
    local f = INSTEAD[name]
    if f ~= nil then
        return f(...)
    elseif name == "ENTITY::GET_ENTITY_MODEL" and (...) == PHONE then
        return "0x1"
    elseif name == "MAP::GET_BLIP_COORDS" and marks.at[(...)] ~= nil then
        local p = marks.at[(...)]
        return p[1], p[2], p[3]
    end
    return call(NATIVE[name] or name, sig, ...)
end

-- Pictures, the phone --------------------------------------------------------

local pictures = {}
function host.gameui.picture_load(path, name)
    local key = pictures[name]
    if key == nil then
        pictures.n = (pictures.n or 0) + 1
        key = me .. ":" .. pictures.n
        pictures[name] = key
    end
    send("pic", { k = key, p = path })
    return key
end
function host.gameui.picture_release()
    return true
end
function host.gameui.group_poll(id)
    local ok, why = real.gameui.group_poll(id)
    if ok == false then
        return nil, "not_found"
    end
    return ok, why
end
function host.gameui.phone.is_open()
    return phone.open
end
real.events.on("nosee_ink:vh_phone", function(e)
    if type(e) == "table" then
        phone.open = e.open == true
    end
end)

-- The small part of VISE's game_ui module that our scripts use
local ui = { phone = {}, map = {} }
function ui.update() end
function ui.phone.app(o)
    -- the picture is a texture of our nosee_ink.ttpf, by the game's hash of its name "nosee_ink_app"; the game gives such a tile no name
    local id, why = real.gameui.phone.app_add(o.id, o.label, "0x772B32A94D4804CF")
    if type(id) ~= "number" then
        return nil, why
    end
    phone.tiles[id % 4294967296] = o.on_open
    if not phone.watched then
        phone.watched = true
        send("watch", {})
        real.events.on("phone_select", function(e)
            if type(e) == "table" and e.home == true and type(e.focused) == "number" then
                local f = phone.tiles[e.focused % 4294967296]
                if f ~= nil then
                    f(e.focused)
                end
            end
        end)
    end
    return id
end
function ui.phone.remove(_, id)
    phone.tiles[id % 4294967296] = nil
    return real.gameui.phone.app_remove(id)
end
function ui.map.sprite()
    return 1 -- ViceHook has no pictures of our own on the map: the game's own sign of a tattoo shop
end
function ui.map.blip(at, o)
    marks.n = marks.n + 1
    local ok, label = pcall(real.gameui.text_key, o.text)
    marks.at[marks.n] = { at.x, at.y, at.z }
    send("mark", { n = marks.n, x = at.x, y = at.y, z = at.z, style = o.style, label = ok and type(label) == "number" and label or 0 })
    return marks.n
end
function ui.map.remove_blip(id)
    marks.at[id] = nil
    send("unmark", { n = id })
    return true
end
function ui.map.remove_sprite() end

local module = require
local function own_require(name)
    if name == "game_ui" then
        return ui
    end
    if name == "ui_kit_draw" then
        return module("nosee_ink_kit_draw") -- our own copy: the one in "lib" belongs to other mods
    end
    return module(name)
end

function host.on_tick(f)
    return real.on_tick(function(dt)
        frame = frame + 1
        target = 0
        f(dt)
        flush(type(dt) == "number" and dt or 0.016)
    end)
end
function host.on_unload(f)
    return real.on_unload(function()
        f()
        send("bye", {})
    end)
end
return { host, own_require }
