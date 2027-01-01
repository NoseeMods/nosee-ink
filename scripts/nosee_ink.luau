-- Nosee Ink 0.3.10.4: tattoos anywhere on the body of Jason and Lucia.
-- This script is the page in the Nosee Mod Menu, the design panel, the keys, the camera and the hints on screen.
-- Everything that touches the skin, the clothes and the pose is in plugins\nosee_ink.asi (see eklenti\nosee_ink.cpp).
-- Needs: scripts\nosee_mod_menu.luau, scripts\lib\ui_kit_draw.luau, scripts\nosee_ink\*.png (previews, buttons)

local Draw = require("ui_kit_draw")

local PAGE, VERSION = "nosee_ink", "0.3.10.4"
local OFF, PANEL, PLACE, DRAW = 0, 1, 2, 3
local FOV = 40.0

-- By hash: some names are missing from the game's name table while it runs.
local N = {
    ped = "0x6471F11FF69D8A77",
    partner = "0xDA47D31E9BE29968",
    offset = "0x4F1ED7B7E7660CD7",
    freeze = "0x294E68AB82610485",
    cam_new = "0x15B993B9A8320786",
    cam_at = "0x611B6219061182BE",
    cam_rot = "0xF52878E69C20597E",
    cam_fov = "0x77262BD6D89991A6",
    cam_show = "0x1B6BD1B0CCD7EE98",
    cam_end = "0x2802AEBAB1981F49",
    cam_on = "0x9EC7FF3778D6A435",
    cam_seen = "0x3AC92C60BBEA0759",
}
-- DEFAULT_SCRIPTED_CAMERA: goes where it is told. DEFAULT_ANIMATED_CAMERA (0x397ED48C) waits for an animation instead.
local SCRIPT_CAMERA = 0x019286A9

local s = { mode = OFF, side = -1, count = 0, erased = 0, note = "", designs = {} } -- what the plugin last said
local user = { list = {}, sheets = {}, at = {}, left = 0, wrong = {} } -- the player's own designs; at[design]: its place on the sheets
local cam, cam_on, view, view_age = nil, false, nil, 0
local cam_time, cam_said = 0, 0 -- for the log
local frozen = nil
local menu_open, menu_age = false, 0
local want_enter, want_mate, leaving = 0, false, false
local toast, toast_left = "", 0
local hello_in, heard = 0, false

local function clamp(x, lo, hi)
    return math.max(lo, math.min(hi, x))
end
local function call(hash, sig, ...)
    return pcall(vise.native.call, hash, sig, ...)
end
local function cmd(t)
    vise.events.emit("nosee_ink:cmd", t)
end
local function say(text)
    toast, toast_left = text, 5
end

-- Keys -------------------------------------------------------------------------

-- Money --------------------------------------------------------------------------------
-- The game's own has no function a mod could call, VISE brings one. Where it is missing (ViceHook) everything is free.
local kit = { machine = false, ink = {}, prices = true, partner = false } -- what the plugin last said, see send_kit
local MACHINE, BOTTLE = 750, 45 -- as in eklenti\atolye.h
local BOTTLES = {
    { "Black", 0x0E0E0E }, { "Red", 0xC8141C }, { "Orange", 0xE8661A }, { "Yellow", 0xF2C81E }, { "Green", 0x1E8C3A },
    { "Blue", 0x1E50C8 }, { "Purple", 0x6A28A8 }, { "Brown", 0x5E3418 }, { "Pink", 0xF07AA8 }, { "White", 0xF0F0F0 },
}
local money = { WALLET = 0x96F2DE61, cash = nil, bank = 0, age = 9 }
function money.look() -- cash nil: no money here
    local ok, n = call("VISE::_ADD_CASH", "u32,i64->i64", money.WALLET, 0)
    money.cash = ok and type(n) == "number" and n >= 0 and n or nil
    local ok2, b = call("VISE::_GET_BANK_BALANCE", "->i64")
    money.bank = money.cash ~= nil and ok2 and type(b) == "number" and b > 0 and b or 0
    money.age = 0
end
function money.enough(sum) -- out of one pocket, never out of both
    money.look()
    return money.cash == nil or money.cash >= sum or money.bank >= sum
end
function money.pay(sum)
    money.look()
    if sum <= 0 or money.cash == nil then
        return
    end
    local ok, left = false, nil
    if money.cash >= sum then
        ok, left = call("VISE::_ADD_CASH", "u32,i64->i64", money.WALLET, -sum)
    elseif money.bank >= sum then
        ok, left = call("VISE::_BANK_DEBIT", "i64->i64", sum)
    end
    vise.log(string.format("[nosee_ink] odeme %d: %s", sum, ok and tostring(left) or "alinamadi"))
    money.look()
end
function money.text(sum)
    return (money.cash == nil or sum <= 0) and "Free" or "$" .. sum
end

-- While tattooing the plugin keeps the keyboard from every other mod, and so from vise.input too. It reads the keys
-- itself, by the clock, and sends them here as bits, in this order. A press is counted there, never here: one press is
-- one step however slow the picture is.
local KEYS = { "W", "A", "S", "D", "Q", "E", "R", "F", "Z", "C", "X", "UP", "DOWN", "LEFT", "RIGHT", "RETURN", "SPACE", "BACK", "LSHIFT", "V", "H", "LMB", "RMB", "G", "MMB", "LCTRL", "Y", "1", "2", "3", "4", "5" }
local now, hit, long, again = {}, {}, {}, {} -- held; just pressed; held for long; just pressed or repeating
local news, keys_age = { x = 0, y = 0, w = 0 }, 9 -- x, y, w: how far the mouse and its wheel went, in the panel
local device = 0 -- used last: 0 keyboard and mouse, 1 Xbox, 2 PlayStation controller

local function take_keys(e)
    local function set(into, bits)
        bits = tonumber(bits) or 0
        for i, k in ipairs(KEYS) do
            if math.floor(bits / 2 ^ (i - 1)) % 2 == 1 then
                into[k] = true
            end
        end
        return into
    end
    news.now, news.long = set({}, e.m), set({}, e.l)
    news.hit, news.again = set(news.hit or {}, e.p), set(news.again or {}, e.r)
    news.sum = news.sum or { 0, 0, 0 }
    news.sum = { news.sum[1] + (tonumber(e.x) or 0), news.sum[2] + (tonumber(e.y) or 0), news.sum[3] + (tonumber(e.w) or 0) }
    keys_age = 0
    device = tonumber(e.d) or 0
end
local function read_keys(dt)
    keys_age = keys_age + dt
    if s.mode ~= OFF and not menu_open and keys_age < 0.5 then
        now, long = news.now or {}, news.long or {}
        hit, again = news.hit or {}, news.again or {}
    else
        now, long, hit, again = {}, {}, {}, {}
        for _, k in ipairs({ "BACK", "RETURN", "SPACE" }) do
            local ok, v = pcall(function() return vise.input.is_down(k) end)
            now[k] = ok and v == true
        end
    end
    local sum = news.sum or { 0, 0, 0 }
    news.x, news.y, news.w = sum[1], sum[2], sum[3]
    news.hit, news.again, news.sum = nil, nil, nil
end
local function axis(from, minus, plus)
    return (from[plus] and 1 or 0) - (from[minus] and 1 or 0)
end

-- The page in the Nosee Mod Menu -------------------------------------------------

-- The two studios, as in nosee_ink_phone.luau: choosing one puts the game's mark on the map there, choosing it again takes it off.
local STUDIOS = {
    { id = "kuzey", name = "Nosee Ink Northside", x = -1220.1, y = 683.8, z = 3.3 },
    { id = "sahil", name = "Nosee Ink Beachside", x = 1981.1, y = -150.6, z = 1.8 },
}
local target = { id = nil, look = 0, gone = 0 }

local function send_page()
    local who = s.side == 0 and "Jason" or s.side == 1 and "Lucia" or nil
    local status = not heard and "The plugin does not answer" or who == nil and "The game is loading" or (who .. ": " .. s.count .. (s.count == 1 and " mod tattoo" or " mod tattoos"))
    if heard and s.note ~= "" then
        status = status .. "  |  " .. s.note
    end
    local items = {}
    for _, p in ipairs(STUDIOS) do
        items[#items + 1] = {
            id = p.id, type = "toggle", value = target.id == p.id, label = p.name,
            help = "Marks this studio on the map and shows the way there. Walk in and press E (controller: right on the D-pad) to get tattooed.",
        }
    end
    for _, item in ipairs({
        {
            id = "yap", type = "action", label = "Get tattooed right here",
            help = "No need to go to a studio: tattooing starts where you stand, the same as with the artist.",
        },
        {
            id = "partner", type = "action", label = "Tattoo " .. (s.side < 0 and "your partner" or (s.side == 1) ~= kit.partner and "Jason" or "Lucia"),
            help = "You do it yourself, with your own machine and ink. Your partner has to stand next to you.",
        },
        {
            id = "fiyat", type = "toggle", value = kit.prices, label = "Studio prices",
            help = "The artist asks for money: more for a large or detailed tattoo. Off: the artist works for free.",
        },
        { id = "durum", type = "info", label = status },
        {
            id = "klasor", type = "action", label = "Open my tattoo folder",
            help = "Put your own pictures here: PNG, JPG or WEBP on white or transparent ground. They appear under User in the studio.",
        },
        {
            id = "geri_al", type = "action", label = "Undo last mod tattoo",
            help = "Removes the last tattoo made with this mod.",
        },
        {
            id = "sil_mod", type = "action", confirm = true, label = "Remove mod tattoos",
            help = "Removes every tattoo made with this mod from this character. Cannot be undone.",
        },
        {
            id = "sil_oyun", type = "action", confirm = true,
            label = "Remove all in-game tattoos",
            help = "Takes off every tattoo this character got in the game's own studios. A backup is kept.",
        },
    }) do
        items[#items + 1] = item
    end
    if s.erased > 0 then
        items[#items + 1] = {
            id = "geri_oyun", type = "action", confirm = true,
            label = "Bring back in-game tattoos (" .. s.erased .. ")",
            help = "Puts back what the row above removed.",
        }
    end
    vise.events.emit("nosee:page", { id = PAGE, title = "Nosee Ink", order = 25, version = VERSION, items = items })
end

local function mark(p) -- a studio of the list
    if target.id == p.id then
        if call("MAP::SET_WAYPOINT_OFF", "->") then
            target.id = nil
        end
    elseif call("HUD::_SET_NEW_WAYPOINT_AT_COORD", "f32,f32,f32,i32->", p.x, p.y, p.z, 0) then
        target.id, target.look, target.gone = p.id, 3, 0 -- the game takes a moment to know its new mark
    else
        say("The map could not be marked")
    end
    send_page()
end
local function watch_mark(dt) -- reached, or taken off on the map by the player
    target.look = target.look - dt
    if target.id == nil or target.look > 0 then
        return
    end
    target.look = 0.5
    local ok, on = call("MAP::IS_WAYPOINT_ACTIVE", "->b")
    target.gone = ok and on == false and target.gone + 1 or 0
    if target.gone >= 3 then
        target.id = nil
        send_page()
    end
end

-- The camera ---------------------------------------------------------------------

local function player()
    local ok, ped = call(N.ped, "->h")
    return ok and ped or nil
end
local function partner() -- the other of the two, when they are there
    local ok, ped = call(N.partner, "->h")
    if not ok or type(ped) ~= "string" and type(ped) ~= "number" then
        return nil
    end
    local ok2, there = call("0xD1F0E9882BD42914", "h->b", ped) -- ENTITY::DOES_ENTITY_EXIST
    return ok2 and there == true and ped or nil
end
local function subject() -- the one the tattoos are made on
    if kit.partner then
        return partner()
    end
    return player()
end
local function near_partner() -- a few steps away at most
    local a, b = player(), partner()
    if a == nil or b == nil then
        return false
    end
    local ok, x, y, z = call("0x6C660BB25792A0F9", "h,b->v3", a, true)
    local ok2, u, v, w = call("0x6C660BB25792A0F9", "h,b->v3", b, true)
    return ok and ok2 and type(z) == "number" and type(w) == "number" and (x - u) ^ 2 + (y - v) ^ 2 < 25 and math.abs(z - w) < 2
end
local still = nil -- the partner, held in place while they are tattooed
local function freeze(on)
    if still ~= nil then
        call(N.freeze, "h,b->", still, false)
        still = nil
    end
    if on and kit.partner then
        still = partner()
        if still ~= nil then
            call(N.freeze, "h,b->", still, true)
        end
    end
    if on then
        frozen = player()
        if frozen ~= nil then
            call(N.freeze, "h,b->", frozen, true)
        end
    elseif frozen ~= nil then
        call(N.freeze, "h,b->", frozen, false)
        local ped = player() -- the handle may have changed meanwhile
        if ped ~= nil then
            call(N.freeze, "h,b->", ped, false)
        end
        frozen = nil
    end
end
local function camera_off()
    if cam_on then
        call(N.cam_show, "b,b,i32,b,b,i32->", false, false, 0, true, false, 0)
        cam_on = false
    end
    if cam ~= nil then
        call(N.cam_end, "i32,b->", cam, false)
        cam = nil
    end
    view = nil
    cam_time, cam_said = 0, 0
end
local function world(ped, x, y, z)
    local ok, a, b, c = call(N.offset, "h,v3->v3", ped, x, y, z)
    if ok and type(a) == "number" and type(b) == "number" and type(c) == "number" then
        return a, b, c
    end
    return nil
end
-- Position and view of the plugin's camera are in the player's own space; the game wants the world's.
local function trouble(what)
    if cam_said == 0 then
        cam_said = 1
        vise.log("[nosee_ink] camera failed: " .. what)
    end
end
local function camera(v)
    local ped = subject()
    if ped == nil then
        return trouble("oyuncu yok")
    end
    local px, py, pz = world(ped, v.px, v.py, v.pz)
    local ax, ay, az = world(ped, v.px + v.fx, v.py + v.fy, v.pz + v.fz)
    local bx, by, bz = world(ped, v.px + v.ux, v.py + v.uy, v.pz + v.uz)
    if px == nil or ax == nil or bx == nil then
        return trouble("no place in the world")
    end
    local fx, fy, fz, ux, uy, uz = ax - px, ay - py, az - pz, bx - px, by - py, bz - pz
    local n = math.sqrt(fx * fx + fy * fy + fz * fz)
    if n < 0.5 or n > 2 then
        return trouble("bad direction " .. tostring(n))
    end
    fx, fy, fz = fx / n, fy / n, fz / n
    local rz = fx * uy - fy * ux -- right = forward x up; only its height is needed
    local pitch, roll, yaw = math.asin(clamp(fz, -1, 1)), math.atan2(-rz, uz), math.atan2(-fx, fy)
    if cam == nil then
        local ok, c = call(N.cam_new, "u32,b->i32", SCRIPT_CAMERA, true)
        if not ok or type(c) ~= "number" or c <= 0 then
            return trouble("oyun kamera vermedi: " .. tostring(c))
        end
        cam = c
        call(N.cam_on, "i32,b->", cam, true)
        call(N.cam_fov, "i32,f32->", cam, FOV)
    end
    -- true says this is a cut, and the game then drops the earlier frames DLSS works with: jagged edges in every movement.
    call(N.cam_at, "i32,v3,b->", cam, px, py, pz, not cam_on)
    call(N.cam_rot, "i32,v3,i32,b->", cam, pitch, roll, yaw, 2, not cam_on)
    if not cam_on then
        call(N.cam_show, "b,b,i32,b,b,i32->", true, false, 0, true, false, 0)
        cam_on = true
    end
end
-- Once, a moment after it was switched on: is the picture really this camera's?
local function check_camera(dt)
    cam_time = cam_time + dt
    if cam_on and cam_time > 2 and cam_said < 2 then
        cam_said = 2
        local ok, on = call(N.cam_seen, "i32->b", cam)
        vise.log("[nosee_ink] camera " .. tostring(cam) .. ", on screen: " .. tostring(ok and on))
        -- A point one metre ahead and 20 cm up: where the plugin takes it to be, and where the game says it is.
        local ped, v = subject(), view
        local x, y, z
        if ped ~= nil and v ~= nil then
            x, y, z = world(ped, v.px + v.fx + v.ux * 0.2, v.py + v.fy + v.uy * 0.2, v.pz + v.fz + v.uz * 0.2)
        end
        if x ~= nil and buffer ~= nil then
            local bx, by = buffer.create(16), buffer.create(16)
            local ok2, seen = call("0x3374F13934AF2850", "v3,buf,buf->b", x, y, z, bx, by) -- GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD
            if ok2 and seen then
                vise.log(string.format("[nosee_ink] nokta: %.4f %.4f, beklenen 0.5000 %.4f", buffer.readf32(bx, 0), buffer.readf32(by, 0), 0.5 - 0.2 / (2 * math.tan(math.rad(FOV / 2)))))
            end
        end
    end
end

-- The look --------------------------------------------------------------------------
-- The places and sizes were measured on the game's own menus (scripts\lib\ui_kit_look.luau): a dark side panel, the
-- slanted tabs of the settings, white bars over the chosen row, button hints at the bottom right.

local K = 1080 / 1041 -- those were measured on a picture 1041 high
local PW, PLACE_W = 744, 560 -- how wide the panel is while choosing and while placing
local X0 = 34 -- its left margin
local INK, TEXT, PINK = { 32, 32, 44, 1 }, { 249, 249, 249, 1 }, { 253, 138, 180, 1 }
local PANEL_INK, SHADE = { 32, 32, 44, 0.96 }, { 2, 2, 4, 0.85 }
local MUTED, LINE, EDGE = { 165, 163, 172, 1 }, { 255, 255, 255, 0.13 }, { 37, 34, 47, 1 }
local TRACK = { 96, 94, 110, 1 }
local TAB, TAB_EDGE, THUMB = { 255, 255, 255, 0.09 }, { 255, 255, 255, 0.2 }, { 255, 255, 255, 0.22 }
local CARD, CARD_ON, WARN = { 214, 213, 219, 1 }, { 252, 252, 253, 1 }, { 255, 176, 66, 1 }
local CAP = 17 * K -- height of the capitals of plain words

-- Words. The game's font lacks some Turkish letters (it shows "?" for them), so the plain letter is drawn and its mark
-- is added as small rectangles.
local MARKS = {
    ["ç"] = { "c", "tail" }, ["Ç"] = { "C", "tail" }, ["ş"] = { "s", "tail" }, ["Ş"] = { "S", "tail" },
    ["ğ"] = { "g", "bar" }, ["Ğ"] = { "G", "bar" }, ["İ"] = { "I", "dot" }, ["ı"] = { "i" },
    ["ö"] = { "o", "dots" }, ["Ö"] = { "O", "dots" }, ["ü"] = { "u", "dots" }, ["Ü"] = { "U", "dots" },
}
local laid, laid_n = {}, 0
local function lay(text, size, face, track, max, upper)
    local key = size .. face .. track .. (upper and "|u|" or "|") .. (max or 0) .. "|" .. text
    if laid[key] ~= nil then
        return laid[key]
    end
    local letters, marks = {}, {}
    for ch in string.gmatch(text, "[^\128-\191][\128-\191]*") do
        local m = MARKS[ch]
        local plain = m ~= nil and m[1] or (#ch == 1 or ch == "°") and ch or "?"
        letters[#letters + 1] = upper and #plain == 1 and string.upper(plain) or plain
        marks[#letters] = m ~= nil and m[2] or nil
    end
    local function wide(n, tail)
        return Draw.measure(table.concat(letters, "", 1, n) .. (tail or ""), size, face, track)
    end
    local n, tail = #letters, ""
    if max ~= nil and wide(n) > max then
        tail = "..."
        while n > 1 and wide(n, tail) > max do
            n = n - 1
        end
    end
    local l = { text = table.concat(letters, "", 1, n) .. tail, w = wide(n, tail), marks = {} }
    for i = 1, n do
        if marks[i] ~= nil then
            l.marks[#l.marks + 1] = { (wide(i - 1) + wide(i)) / 2, marks[i], letters[i] == string.lower(letters[i]) }
        end
    end
    if laid_n > 400 then
        laid, laid_n = {}, 0
    end
    laid[key], laid_n = l, laid_n + 1
    return l
end
-- o: cap (height of the capitals), face, color, align, track, max (cut with "..." past it), upper, shadow.
-- y is the top of the capitals. Returns the width.
local sizes = {}
local function size_of(cap, face)
    local k = face .. cap .. Draw.font_source()
    if sizes[k] == nil then
        sizes[k] = Draw.cap_size(cap, face)
    end
    return sizes[k]
end
local function put(text, x, y, o)
    local cap, face, track, color = o.cap or CAP, o.face or "plain", o.track or 0.9, o.color or TEXT
    local size = size_of(cap, face)
    local l = lay(text, size, face, track, o.max, o.upper)
    x = o.align == "right" and x - l.w or o.align == "center" and x - l.w / 2 or x
    if o.measure then
        return l.w
    end
    if o.shadow then
        Draw.text(l.text, x + 1.6, y + 1.6, { size = size, face = face, color = SHADE, capline = true, tracking = track })
    end
    Draw.text(l.text, x, y, { size = size, face = face, color = color, capline = true, tracking = track })
    local t = math.max(2, cap * 0.13)
    for _, m in ipairs(l.marks) do
        local c, top = x + m[1], y - t * 1.9 + (m[3] and cap * 0.26 or 0)
        if m[2] == "tail" then
            Draw.rect(c - t / 2, y + cap, t, t * 1.8, color)
        elseif m[2] == "bar" then
            Draw.rect(c - t * 1.4, top, t * 2.8, t, color)
        elseif m[2] == "dots" then
            Draw.rect(c - t * 1.5, top, t, t, color)
            Draw.rect(c + t * 0.5, top, t, t, color)
        else
            Draw.rect(c - t / 2, top, t, t, color)
        end
    end
    return l.w
end
local function title(text, x, y, cap, color, align, max)
    return put(text, x, y, { upper = true, cap = cap, face = "condensed", color = color, align = align, track = cap * 0.045, max = max })
end

-- Small pictures: nosee_ink\arayuz.png, made by arac\arayuz_hazirla.py. { column, row, cells wide }
local GLYPHS = {}
for row, names in ipairs({
    { "cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "l3", "r3", "ls", "rs", "dpad", "dpad_lr", "dpad_ud", "warn" },
    { "W", "A", "S", "D", "Q", "E", "R", "F", "Z", "C", "X", "V", "H", "up", "down", "left" },
    { "right", "mouse", "wheel", "lmb", "rmb", "pointer", "folder", "lr_keys", "ud_keys", "G", "dpad_r", "B" },
}) do
    for i, name in ipairs(names) do
        GLYPHS[name] = { i - 1, row - 1, 1 }
    end
end
for i, name in ipairs({ "Enter", "Space", "Back", "Shift", "on", "off" }) do
    GLYPHS[name] = { i * 2 - 2, 3, 2 }
end
GLYPHS.mmb = { 12, 3, 1 }
for i, name in ipairs({ "brush", "eraser", "picker", "stencil", "bucket", "undo", "redo", "view", "turn_l", "turn_r", "body", "hair", "round", "soft", "spray", "palette" }) do
    GLYPHS[name] = { i - 1, 4, 1 } -- for drawing: plain white, they take a colour
end
local function glyph_size(name, h)
    if string.sub(name, 1, 4) == "btn_" then
        return Draw.button_size(name, h) -- the game's own
    end
    return h * GLYPHS[name][3], h
end
local function glyph(name, x, y, h, color) -- returns its width
    local w, tall = glyph_size(name, h)
    if string.sub(name, 1, 4) == "btn_" then
        Draw.icon(name, x, y + (h - tall) / 2, w, tall, color)
        return w
    end
    local g, pic = GLYPHS[name], Draw.picture("nosee_ink/arayuz.png", "nosee_ink_arayuz")
    if pic ~= nil then
        Draw.image(pic, x, y, w, h, color, { g[1] / 16, g[2] / 5, (g[1] + g[3]) / 16, (g[2] + 1) / 5 })
    end
    return w
end
-- What is pressed for what, by the device used last. Everything the keyboard does a controller does too.
local BUTTONS = {
    [0] = { ok = { "Enter" }, back = { "Back" }, alt = { "X" }, hair = { "H" }, view = { "V" }, tabs = { "Q", "E" }, packs = { "F", "R" }, near = { "C", "Z" }, look = { "rmb" },
        ink = { "Space" }, move = { "W", "A", "S", "D" }, drag = { "rmb", "mouse" }, turn_cam = { "mouse" }, size = { "wheel" }, turn = { "Q", "E" }, fast = { "Shift" }, rows = { "ud_keys" }, change = { "lr_keys" }, areas = { "G" }, toggle = { "Space" }, take = { "E" }, pen = { "lmb" }, spin = { "rmb" }, pan = { "mmb" }, brush = { "Shift", "wheel" } },
    [1] = { ok = { "btn_a" }, back = { "btn_b" }, alt = { "btn_x" }, hair = { "btn_y" }, view = { "btn_r3" }, tabs = { "btn_lb", "btn_rb" }, packs = { "btn_lt", "btn_rt" }, near = { "btn_l3" },
        look = { "btn_rs" }, turn_cam = { "btn_rs" }, ink = { "btn_a" }, move = { "btn_ls" }, size = { "btn_lt", "btn_rt" }, turn = { "btn_lb", "btn_rb" }, fast = { "btn_l3" }, rows = { "btn_dpad_ud" }, change = { "btn_dpad_lr" }, toggle = { "btn_a" }, take = { "dpad_r" }, pen = { "btn_a" }, spin = { "btn_rs" }, brush = { "btn_lt", "btn_rt" } },
    [2] = { ok = { "cross" }, back = { "circle" }, alt = { "square" }, hair = { "triangle" }, view = { "r3" }, tabs = { "l1", "r1" }, packs = { "l2", "r2" }, near = { "l3" },
        look = { "rs" }, turn_cam = { "rs" }, ink = { "cross" }, move = { "ls" }, size = { "l2", "r2" }, turn = { "l1", "r1" }, fast = { "l3" }, rows = { "dpad_ud" }, change = { "dpad_lr" }, toggle = { "cross" }, take = { "dpad_r" }, pen = { "cross" }, spin = { "rs" }, brush = { "l2", "r2" } },
}
local function button(what, x, y, h, color) -- one or two glyphs; returns their width
    local w = 0
    for i, name in ipairs((BUTTONS[device] or BUTTONS[0])[what]) do
        w = w + (i > 1 and 3 or 0)
        w = w + glyph(name, x + w, y, h, color)
    end
    return w
end
local function button_width(what, h)
    local w = 0
    for i, name in ipairs((BUTTONS[device] or BUTTONS[0])[what]) do
        w = w + (i > 1 and 3 or 0) + glyph_size(name, h)
    end
    return w
end
-- Bottom right, as the game shows them: WORD (button) pairs. { what, word, color }
local function hints(list, edge, up) -- edge: where they end, if not at the right of the screen; up: how much higher
    local x, y, h = edge or Draw.width() - 40, 991 * K - (up or 0), 30 * K
    -- A single backdrop keeps long keyboard legends within the drawing budget.
    local backdrop = device == 0 and #list >= 6
    if backdrop then
        local width = 0
        for _, item in ipairs(list) do
            width = width + button_width(item[1], h) + 31 + put(item[2], 0, 0, { face = "heavy", track = 1.35, measure = true })
        end
        Draw.rect(x - width + 4, y - 14, width + 12, h + 16, PANEL_INK)
    end
    for i = #list, 1, -1 do
        local w = button_width(list[i][1], h)
        x = x - w
        button(list[i][1], x, y - 6 * K, h)
        x = x - 11
        x = x - put(list[i][2], x, y, { face = "heavy", track = 1.35, align = "right", color = list[i][3], shadow = not backdrop }) - 20
    end
end

local function bar(x, y, w, h) -- the chosen row: white, running out to grey as the game's does
    Draw.rect(x, y, w * 0.42 + 1, h, TEXT)
    if not Draw.icon("row_selected", x + w * 0.42, y, w * 0.58, h, nil, { 0.45, 0, 0.95, 1 }) then
        Draw.rect(x + w * 0.42, y, w * 0.58, h, { 110, 107, 114, 1 })
        Draw.shape("fade_right", x + w * 0.42, y, w * 0.58, h, TEXT)
    end
end
local function rule(x, y, w) -- pink, fading out
    Draw.rect(x, y, w * 0.35, 2, PINK)
    Draw.shape("fade_right", x + w * 0.35, y, w * 0.65, 2, PINK)
end

-- What there is to choose from ---------------------------------------------------------

local SHEET = 12 -- previews in a row and in a column of one sheet, see arac\tasarim_hazirla.py
local COLS, SIZE, GAP = 5, 124, 13 -- of the cards
local HEAD, ROW = 58, 128 -- height of a pack's name and of a row in "My tattoos"
local GY, GH = 172, 640 -- where the list is shown
local cats = {} -- { name, count, packs = { { name, list = { { n, title } } } } }
local game_from = nil -- the first of the game's own tattoos; they have sheets of their own, oyunN.png
local by_n = {} -- where a design is: { pack, place in it }
local mine = { v = 0, rows = {} }
local tabs = {} -- { name, id, items, lines, height, sel, scroll, to }; an item: { x, y, w, h, row, pack, d or r or folder }
local tab = 3
local kept = {} -- by a tab's name: what was chosen there
local row_at = 2 -- of the list while placing
local pull = { wide = 0, tall = 0 } -- which end moves when it is stretched. 0: both, 1: only the right or upper one, -1: only the left or lower one
-- The parts of the body: their names, where the tattoo lies and where it is switched off. list: in the order shown, those
-- it lies on first; at: the chosen one, by its number.
local areas = { open = false, names = {}, touch = {}, hide = {}, list = {}, lies = 0, at = 1 }
-- The colours the design being placed is made of: { was, now }, now nil as long as it is not changed. at: the chosen one, 0 all.
local inks = { open = false, list = {}, at = 1 }
local ask, ask_for = 0, "" -- a second press is waited for: seconds left, and of what
local looked = -1
local tab_scroll = 0
local mode_age = 0 -- seconds since the panel or the placing began
local mouse = { x = 372, y = 500, on = false }
local art = { -- drawing on the skin, see art.enter; what is set stays as it is until the game is closed
    tool = 1, shape = 1, size = 12, other = 160, gap = 0.25, alpha = 1, rot = 0, own = false, colour = 1, at = 1, design = 1, -- at: which pack
    n = 0, back = 0, row = "tool", pen = false, drag = nil, wet = {}, boxes = {}, -- n: strokes so far; back: those taken back
}
local edited = nil -- the row of "My tattoos" that is being changed

local function find(c)
    return tabs[clamp(c, 1, math.max(1, #tabs))]
end
local function build_tab(t, c)
    t.items, t.lines, t.height = {}, {}, 0
    local y, row = 0, 0
    local function item(i, x, w, h)
        i.x, i.y, i.w, i.h, i.row = x, y, w, h, row
        t.items[#t.items + 1] = i
    end
    if t.id == "shop" then
        for n = -1, #BOTTLES - 1 do
            row = row + 1 -- the bottles are only named by their colour: a letter is a piece, and there are 400 in a frame
            item({ shop = n }, X0, PW - 2 * X0 - 4, 56)
            y = y + 56
        end
        t.height = y
        return
    end
    if t.id == "mine" then
        for i, r in ipairs(mine.rows) do
            row = i
            item({ r = r }, X0, PW - 2 * X0 - 4, ROW)
            y = y + ROW
        end
        t.height = y
        return
    end
    if c.user then
        row = 1
        item({ folder = true }, X0, PW - 2 * X0 - 4, 64)
        y, row = y + 64 + 8, 2
        item({ canvas = true }, X0, PW - 2 * X0 - 4, 64)
        y = y + 64 + 16
        local function line(text, color)
            t.lines[#t.lines + 1] = { y = y, text = text, color = color }
            y = y + 34
        end
        if user.left > 0 then
            line("Preparing your pictures, " .. user.left .. " left", PINK)
        end
        if c.count == 0 then
            line("Put your own pictures in the folder: PNG, JPG or WEBP", TEXT)
            line("on a white or transparent background.", TEXT)
            line("They appear here by themselves.", MUTED)
        end
        for i = 1, math.min(3, #user.wrong) do
            line(user.wrong[i], WARN)
        end
        if #user.wrong > 3 then
            line("and " .. #user.wrong - 3 .. " more", WARN)
        end
    end
    for _, p in ipairs(c.packs) do
        t.lines[#t.lines + 1] = { y = y, pack = p }
        y = y + HEAD
        for i, d in ipairs(p.list) do
            local col = (i - 1) % COLS
            if col == 0 then
                row = row + 1
                y = y + (i > 1 and SIZE + GAP or 0)
            end
            item({ d = d, pack = p, i = i, first = i == 1 }, X0 + col * (SIZE + GAP), SIZE, SIZE)
        end
        y = y + SIZE + GAP + 6
    end
    t.height = y - GAP
end
local function build() -- after the designs or the tattoos on the body changed
    for _, t in ipairs(tabs) do
        kept[t.name] = { sel = t.sel, scroll = t.scroll }
    end
    local name = tabs[tab] ~= nil and tabs[tab].name or nil
    tabs = { { name = "My tattoos", id = "mine" } }
    for _, c in ipairs(cats) do
        tabs[#tabs + 1] = { name = c.name, id = "cat", cat = c }
    end
    if not kit.partner then
        tabs[#tabs + 1] = { name = "Supplies", id = "shop" }
    end
    for i, t in ipairs(tabs) do
        build_tab(t, t.cat)
        local k = kept[t.name] or {}
        t.sel, t.scroll = clamp(k.sel or 1, 1, math.max(1, #t.items)), k.scroll or 0
        if t.name == name then
            tab = i
        end
    end
    tab = clamp(tab, 1, #tabs)
end
local function sort_packs() -- a design's group is "category>pack"
    -- The player's own come first; that category is there even when it is empty, it opens the folder.
    cats, by_n = { { name = "User", count = 0, packs = {}, user = true } }, {}
    local seen = { User = cats[1] }
    local function add(d, n)
        local group = type(d.group) == "string" and d.group or ""
        local main, name = string.match(group, "^(.-)>(.+)$")
        if main == nil or main == "" then
            main, name = "Other", name or group ~= "" and group or "Other"
        end
        local c = seen[main]
        if c == nil then
            c = { name = main, count = 0, packs = {} }
            seen[main] = c
            cats[#cats + 1] = c
        end
        local key = main .. ">" .. name
        if seen[key] == nil then
            seen[key] = { name = name, key = key, list = {} }
            c.packs[#c.packs + 1] = seen[key]
        end
        local l = seen[key].list
        l[#l + 1] = { n = n, title = d.title }
        by_n[n] = { seen[key], #l }
        c.count = c.count + 1
    end
    for _, d in ipairs(user.list) do
        add(d, d.n)
    end
    game_from = nil
    for i, d in ipairs(s.designs) do
        if game_from == nil and string.sub(d.group or "", 1, 8) == "In-Game>" then
            game_from = i - 1
        end
        if d.group ~= "-" then -- a tattoo of the game that this version of it does not have
            add(d, i - 1)
        end
    end
    for i = 3, #cats do -- the game's own tattoos come right after the player's
        if cats[i].name == "In-Game" then
            table.insert(cats, 2, table.remove(cats, i))
        end
    end
    build()
end

-- The sheets with the player's own designs get a new name whenever they change; the old ones are let go.
local sheets_made = math.huge -- of the game's own tattoos
vise.events.on("nosee_ink:sheets", function(p)
    sheets_made = type(p) == "table" and tonumber(p.n) or sheets_made
end)
local sheets, clock = {}, 0 -- by file: { key, name, used, again }
local function user_sheet(file)
    local p = sheets[file]
    if p == nil then
        p = { name = "nosee_ink_" .. string.gsub(file, "%W", "_"), again = 0, tries = 0 }
        sheets[file] = p
    end
    p.used = clock
    local g = vise.gameui
    if p.key == nil and p.tries < 5 and clock >= p.again and type(g) == "table" and type(g.picture_load) == "function" then
        p.tries, p.again = p.tries + 1, clock + 1
        local ok, key, why = pcall(g.picture_load, "nosee_ink/" .. file, p.name)
        if ok and type(key) == "string" then
            p.key = key
        else
            vise.log("[nosee_ink] " .. file .. " yuklenmedi: " .. tostring(ok and why or key))
        end
    end
    return p.key ~= nil and p or nil
end
local function tidy_sheets(dt)
    clock = clock + dt
    local many = 0 -- of the game's own tattoos
    for file in pairs(sheets) do
        many = many + (string.sub(file, 1, 4) == "oyun" and 1 or 0)
    end
    for file, p in pairs(sheets) do
        local listed = false
        for _, sh in ipairs(user.sheets) do
            listed = listed or sh.file == file
        end
        if not listed and clock - p.used > (string.sub(file, 1, 4) == "oyun" and many <= 2 and 4 or 0.3) then
            sheets[file] = nil
            local g = vise.gameui
            if p.key ~= nil and type(g) == "table" and type(g.picture_release) == "function" then
                pcall(g.picture_release, p.key)
            end
            return
        end
    end
end
local function preview(n, x, y, size)
    -- VISE holds sixteen pictures for all scripts together, so many designs share one sheet.
    if n < 0 then
        return
    end
    local mine_at = user.at[n]
    if mine_at ~= nil then
        local c, sh = mine_at % (SHEET * SHEET), user.sheets[math.floor(mine_at / (SHEET * SHEET)) + 1]
        local pic = sh ~= nil and user_sheet(sh.file) or nil
        if pic ~= nil then
            local u, v = c % SHEET / SHEET, math.floor(c / SHEET) / sh.rows
            Draw.image(pic, x, y, size, size, nil, { u, v, u + 1 / SHEET, v + 1 / sh.rows })
        end
        return
    end
    if game_from ~= nil and n >= game_from then -- fifteen sheets: only those in sight are kept
        local at = n - game_from
        if math.floor(at / (SHEET * SHEET)) >= sheets_made then -- still being made, see make_sheets in nosee_ink.cpp
            return
        end
        local pic, c = user_sheet("oyun" .. math.floor(at / (SHEET * SHEET)) + 1 .. ".png"), at % (SHEET * SHEET)
        if pic ~= nil then
            local u, v = c % SHEET / SHEET, math.floor(c / SHEET) / SHEET
            Draw.image(pic, x, y, size, size, nil, { u, v, u + 1 / SHEET, v + 1 / SHEET })
        end
        return
    end
    local cell = n % (SHEET * SHEET)
    local sheet = "sayfa" .. math.floor(n / (SHEET * SHEET)) + 1
    local pic = Draw.picture("nosee_ink/" .. sheet .. ".png", "nosee_ink_" .. sheet)
    if pic ~= nil then
        local u, v = cell % SHEET / SHEET, math.floor(cell / SHEET) / SHEET
        Draw.image(pic, x, y, size, size, nil, { u, v, u + 1 / SHEET, v + 1 / SHEET })
    end
end
local function card(n, x, y, size, on)
    if on then
        Draw.rect(x - 6, y - 6, size + 12, size + 12, PINK)
        Draw.rect(x - 2, y - 2, size + 4, size + 4, INK)
    end
    Draw.rect(x, y, size, size, on and CARD_ON or CARD)
    preview(n, x + size * 0.05, y + size * 0.05, size * 0.9)
end

-- The panel ----------------------------------------------------------------------------

local TAB_Y, TAB_H, TABS_L, TABS_R = 104, 35, 84, PW - 84
local tab_box = {} -- where each tab was drawn, for the mouse
local function draw_tabs()
    local size, pad, gap = 18 * K, 15, 5
    local h = 24
    local names = (BUTTONS[device] or BUTTONS[0]).tabs
    glyph(names[1], X0, TAB_Y + (TAB_H - h * 1.2) / 2, h * 1.2)
    glyph(names[2], PW - X0 - glyph_size(names[2], h * 1.2), TAB_Y + (TAB_H - h * 1.2) / 2, h * 1.2)
    local x, xs, ws = 0, {}, {}
    for i, t in ipairs(tabs) do
        ws[i] = put(t.name, 0, 0, { upper = true, cap = size, face = "condensed", track = 0.5, measure = true }) + pad * 2
        xs[i] = x
        x = x + ws[i] + gap
    end
    local room, all = TABS_R - TABS_L, x - gap
    local want = clamp(tab_scroll, xs[tab] + ws[tab] - room + (tab < #tabs and 60 or 0), xs[tab] - (tab > 1 and 60 or 0))
    want = clamp(want, 0, math.max(0, all - room))
    tab_scroll = want
    Draw.clip({ TABS_L, TAB_Y, room, TAB_H })
    Draw.fade_x(want > 0.5 and TABS_L or -9999, all - want > room + 0.5 and TABS_R or 9999, 50)
    tab_box = {}
    for i, t in ipairs(tabs) do
        local l = TABS_L + xs[i] - want
        if l < TABS_R and l + ws[i] > TABS_L then
            local on = i == tab
            tab_box[#tab_box + 1] = { i, l, l + ws[i] }
            if on then
                for k = 0, 3 do -- leaning, as the game's
                    Draw.rect(l + 2 - k * 0.8, TAB_Y + k * TAB_H / 4, ws[i] - 1, TAB_H / 4, TEXT)
                end
            else
                Draw.rect(l + 1, TAB_Y, ws[i] - 1, TAB_H, TAB)
                Draw.rect(l + 1, TAB_Y, ws[i] - 1, 1, TAB_EDGE)
                Draw.rect(l + 1, TAB_Y + TAB_H - 1, ws[i] - 1, 1, TAB_EDGE)
            end
            put(t.name, l + pad, TAB_Y + (TAB_H - size) / 2, { upper = true, cap = size, face = "condensed", track = 0.5, color = on and INK or t.id == "mine" and PINK or TEXT })
        end
    end
    Draw.fade_x(nil)
    Draw.clip(nil)
end
local function draw_list(t, dt)
    local most = math.max(0, t.height - GH)
    t.to = clamp(t.to or t.scroll, 0, most)
    t.scroll = math.abs(t.to - t.scroll) < 0.5 and t.to or t.scroll + (t.to - t.scroll) * (1 - math.exp(-dt * 18))
    local y0 = GY - t.scroll
    Draw.clip({ 0, GY - 8, PW, GH + 16 })
    for _, l in ipairs(t.lines) do
        local y = y0 + l.y
        if y > GY - HEAD - 8 and y < GY + GH + 8 then
            if l.pack ~= nil then
                title(l.pack.name, X0, y + 15, 21, TEXT, nil, PW - 2 * X0 - 80)
                put(tostring(#l.pack.list), PW - X0 - 4, y + 18, { cap = 16, color = MUTED, align = "right" })
            else
                put(l.text, X0, y + 6, { cap = 16.5, color = l.color, max = PW - 2 * X0 })
            end
        end
    end
    local chosen = nil
    for i, it in ipairs(t.items) do
        local y = y0 + it.y
        if y + it.h > GY - 8 and y < GY + GH + 8 then
            local on = i == t.sel
            if it.d ~= nil then
                if on then
                    chosen = it
                else
                    card(it.d.n, it.x, y, it.w, false)
                end
            elseif it.shop ~= nil then
                local b, ink = BOTTLES[it.shop + 1], on and INK or TEXT
                if on then
                    bar(it.x, y, it.w, it.h - 1)
                else
                    Draw.rect(it.x, y + it.h - 1, it.w, 1, LINE)
                end
                local mid = y + it.h / 2
                if b ~= nil then
                    Draw.rect(it.x + 14, mid - 15, 30, 30, EDGE)
                    Draw.rect(it.x + 16, mid - 13, 26, 26, { math.floor(b[2] / 65536) % 256, math.floor(b[2] / 256) % 256, b[2] % 256, 1 })
                end
                put(b ~= nil and b[1] or "Tattoo machine", it.x + 60, mid - CAP / 2, { color = ink })
                local have = b ~= nil and (kit.ink[it.shop + 1] or 0) or nil
                put(have == nil and (kit.machine and "Yours" or "") or have > 0 and have .. " left" or "", it.x + it.w - 130, mid - CAP / 2, { color = on and { 70, 69, 82, 1 } or MUTED, align = "right" })
                if have ~= nil or not kit.machine then
                    put(money.text(have ~= nil and BOTTLE or MACHINE), it.x + it.w - 16, mid - CAP / 2, { color = ink, align = "right" })
                end
            elseif it.folder or it.canvas then
                if on then
                    bar(it.x, y, it.w, it.h)
                else
                    Draw.rect(it.x, y, it.w, it.h, TAB)
                end
                glyph(it.canvas and "brush" or "folder", it.x + 16, y + 15, 34, on and INK or TEXT)
                put(it.canvas and "Draw it yourself (experimental)" or "Open my picture folder", it.x + 66, y + it.h / 2 - CAP / 2, { color = on and INK or TEXT })
            else
                local r = it.r
                if on then
                    bar(it.x, y, it.w, it.h - 1)
                else
                    Draw.rect(it.x, y + it.h - 1, it.w, 1, LINE)
                end
                if r.n >= 0 then
                    card(r.n, it.x + 10, y + 10, it.h - 21, false)
                end
                local sure = on and ask > 0 and ask_for == "remove"
                put(r.title, it.x + 136, y + 41, { color = on and INK or TEXT, max = it.w - 160 })
                put(sure and "Press again to remove it" or r.info, it.x + 136, y + 73, { cap = 15.5, color = sure and { 190, 24, 70, 1 } or on and { 70, 69, 82, 1 } or MUTED, max = it.w - 160 })
            end
        end
    end
    if chosen ~= nil then -- last: its frame lies over the others
        card(chosen.d.n, chosen.x, y0 + chosen.y, chosen.w, true)
    end
    Draw.clip(nil)
    if most > 0 then
        local len = math.max(40, GH * GH / t.height)
        Draw.rect(PW - 16, GY + (GH - len) * t.scroll / most, 6, len, THUMB)
    end
end
local function draw_panel(dt)
    local t = find(tab)
    if t == nil then
        return
    end
    Draw.rect(0, 0, PW, 1080, PANEL_INK)
    title("Nosee Ink", X0, 42, 33, TEXT)
    put(s.side == 1 and "Lucia" or "Jason", PW - X0, 50, { color = MUTED, align = "right" })
    draw_tabs()
    draw_list(t, dt)
    local it = t.items[t.sel]
    -- What is chosen, large
    local y = 846
    if it ~= nil and (it.d ~= nil or it.r ~= nil) then
        Draw.rect(X0, 828, PW - 2 * X0, 1.5, LINE)
        local n = it.d ~= nil and it.d.n or it.r.n
        if n >= 0 then
            Draw.rect(X0, y, 190, 190, CARD_ON)
            preview(n, X0 + 8, y + 8, 174)
        end
        local x = n >= 0 and X0 + 216 or X0
        title(it.d ~= nil and it.d.title or it.r.title, x, y + 8, 27, TEXT, nil, PW - X0 - x)
        rule(x, y + 50, PW - X0 - x)
        put(it.d ~= nil and it.pack.name or it.r.info, x, y + 72, { color = TEXT, max = PW - X0 - x })
        put(it.d ~= nil and it.i .. " / " .. #it.pack.list or t.sel .. " / " .. #t.items, x, y + 108, { color = MUTED })
        if it.d ~= nil and #t.cat.packs > 1 then
            local w = button("packs", x, y + 148, 28)
            put("Next pack", x + w + 10, y + 153, { cap = 15.5, color = MUTED })
        end
    elseif t.id == "shop" then
        Draw.rect(X0, 828, PW - 2 * X0, 1.5, LINE)
        if money.cash ~= nil then
            put("Cash $" .. money.cash .. ", bank $" .. money.bank, X0, y + 8, { color = TEXT })
        end
        put("For drawing, and for tattooing your partner yourself", X0, y + 48, { cap = 16.5, color = MUTED })
    elseif t.id == "mine" then
        put("No tattoos yet. Pick a design in another tab.", X0, GY + 20, { color = MUTED })
    end
    local leave = ask > 0 and ask_for == "exit"
    local l = {}
    if it ~= nil and it.d ~= nil then
        l[1] = { "ok", "PLACE" }
    elseif it ~= nil and (it.folder or it.canvas) then
        l[1] = { "ok", "OPEN" }
    elseif it ~= nil and it.shop ~= nil then
        l[1] = { "ok", "BUY" }
    elseif it ~= nil then
        if it.r.hash == nil then
            l[1] = { "ok", "ADJUST" }
        end
        l[#l + 1] = { "alt", "REMOVE", ask > 0 and ask_for == "remove" and PINK or nil }
    end
    l[#l + 1] = { "look", "LOOK AROUND" }
    if t.id ~= "mine" then
        l[#l + 1] = { "near", "ZOOM" }
    end
    l[#l + 1] = { "hair", "HAIR" }
    l[#l + 1] = { "back", leave and "PRESS AGAIN TO LEAVE" or "LEAVE", leave and PINK or nil }
    hints(l)
    if mouse.on then
        glyph("pointer", mouse.x - 5, mouse.y - 3, 38)
    end
end

local function paint(c)
    c = c == 0 and 0x0E0E0E or c -- the tone of the ink in the previews
    return { math.floor(c / 65536) % 256, math.floor(c / 256) % 256, c % 256, 1 }
end
local function sure(what) -- true at the second press
    if ask > 0 and ask_for == what then
        ask = 0
        return true
    end
    ask, ask_for = 3, what
    return false
end
-- Drawing ------------------------------------------------------------------------------
-- The player's own hand on the skin itself. Laid out as the painting screen of Rust, whose players know it: tools,
-- brush and colours on the right, undo and the view at the top left, the body between them. This script moves the
-- pointer and holds the brush; where that is on the skin is found by the plugin (see "drawing on the skin" there).
art.RW = 404 -- how wide the panel on the right is
art.TOOLS = { "brush", "eraser", "picker", "stencil", "bucket" }
art.TOOL_NAMES = { "Brush", "Eraser", "Pick a colour", "Stencil", "Fill" }
art.SHAPES = { "round", "soft", "spray" }
art.SPRAY = 3
art.fresh, art.on = {}, false -- the end of the line that the plugin has not sent yet; the pointer is on the skin
art.SHAPE_NAMES = { "Round", "Soft", "Spray" }
-- { colour, the bottle it is made of: as atolye::bottle_of says }
art.PALETTE = {
    { 0x24242A, 1 }, { 0x6B6F73, 1 }, { 0xF0F0F0, 10 }, { 0x4F2E1E, 8 }, { 0x733222, 2 }, { 0xAD4F18, 3 }, { 0xC48F4E, 3 }, { 0x78305F, 9 },
    { 0x7C1520, 2 }, { 0xB0221C, 2 }, { 0xF62B22, 2 }, { 0xFF4F2A, 9 }, { 0xFF6C0C, 3 }, { 0xFF8F0C, 3 }, { 0xFFB018, 4 }, { 0xFFD60A, 4 },
    { 0xCBD022, 4 }, { 0x7CB33C, 5 }, { 0x23913C, 5 }, { 0x065F2A, 5 }, { 0x1B4A2C, 5 }, { 0x0CAE9E, 5 }, { 0x04758C, 6 }, { 0x08A5D2, 6 },
    { 0x4DB6FF, 6 }, { 0x1757CC, 6 }, { 0x1A2C70, 6 }, { 0x3E3092, 6 }, { 0x6448A8, 7 }, { 0x9F6FD0, 7 }, { 0xD2358E, 9 }, { 0xDF6787, 9 },
}
-- What can be set for each tool: the rows a controller goes through, and the arrow keys
art.ROWS = {
    { "tool", "shape", "size", "gap", "alpha", "colour" }, { "tool", "shape", "size", "alpha" }, { "tool" },
    { "tool", "pack", "design", "size", "alpha", "rot", "own" }, { "tool", "colour", "alpha" },
}
art.MORE = { "undo", "redo", "part", "zoom", "save" }
art.STENCILS = 16 -- on a page
function art.rows()
    local l = {}
    for _, from in ipairs({ art.ROWS[art.tool], art.MORE }) do
        for _, id in ipairs(from) do
            l[#l + 1] = id
        end
    end
    return l
end
function art.edge() -- where the panel begins
    return Draw.width() - art.RW
end
function art.enter()
    art.row, art.pen, art.drag, art.wet, toast_left = "tool", false, nil, {}, 0
    art.fresh, art.on = {}, false
    mouse.x, mouse.y, mouse.on = art.edge() / 2, 540, true
end
function art.packs() -- all there are, one after the other
    local l = {}
    for _, c in ipairs(cats) do
        for _, p in ipairs(c.packs) do
            l[#l + 1] = p
        end
    end
    return l
end
function art.pack()
    local l = art.packs()
    if #l == 0 then
        return nil
    end
    art.at = (art.at - 1) % #l + 1
    art.design = clamp(art.design, 1, #l[art.at].list)
    return l[art.at]
end
function art.set_tool(i)
    local was = art.tool
    art.tool = (i - 1) % #art.TOOLS + 1
    if (was == 4) ~= (art.tool == 4) then -- a stencil has a size of its own
        art.size, art.other = art.other, art.size
    end
    local there = false
    for _, id in ipairs(art.rows()) do
        there = there or id == art.row
    end
    if not there then
        art.row = "tool"
    end
end
function art.set_colour(i)
    art.colour = (i - 1) % #art.PALETTE + 1
    if art.tool == 2 or art.tool == 3 then
        art.set_tool(1)
    end
end
function art.step(id, by) -- one step of a row; 0: the row was chosen itself
    local on = by == 0 and 1 or by
    if id == "tool" then
        art.set_tool(art.tool + on)
    elseif id == "shape" then
        art.shape = (art.shape - 1 + on) % #art.SHAPES + 1
    elseif id == "size" then
        art.size = clamp(art.size * 1.12 ^ by, 1, 300)
    elseif id == "gap" then
        art.gap = clamp(art.gap + 0.05 * by, 0.05, 3)
    elseif id == "alpha" then
        art.alpha = clamp(art.alpha + 0.05 * by, 0.05, 1)
    elseif id == "rot" then
        art.rot = (art.rot + 5 * by + 180) % 360 - 180
    elseif id == "own" then
        art.own = not art.own
    elseif id == "colour" then
        art.set_colour(art.colour + on)
    elseif id == "pack" then
        art.at, art.design = art.at + on, 1
        art.pack()
    elseif id == "design" then
        local p = art.pack()
        art.design = p ~= nil and (art.design - 1 + on) % #p.list + 1 or 1
    elseif id == "page" then
        local p = art.pack()
        local last = p ~= nil and math.floor((#p.list - 1) / art.STENCILS) or 0
        local page = (math.floor((art.design - 1) / art.STENCILS) + on) % (last + 1)
        art.design = page * art.STENCILS + 1
    elseif id == "part" then
        cmd({ act = "part", d = on })
    elseif by < 0 then
        return
    elseif id == "undo" or id == "redo" then
        cmd({ act = "art_" .. id })
    elseif id == "save" then
        cmd({ act = "art_save" })
    elseif id == "view" or id == "hair" then
        cmd({ act = id })
    end
end
-- The sliders: from what to what, and whether they go by size or by ratio
art.SLIDERS = { size = { 1, 300, true }, gap = { 0.05, 3, true }, alpha = { 0.05, 1 }, rot = { -180, 180 } }
art.NAMES = { size = "Size", gap = "Spacing", alpha = "Opacity", rot = "Rotation" }
art.TRACK = { 116, 178 } -- from the left edge of the panel, and how long
function art.slide(id)
    local r, k = art.SLIDERS[id], clamp((mouse.x - art.edge() - art.TRACK[1]) / art.TRACK[2], 0, 1)
    art[id] = r[3] and r[1] * (r[2] / r[1]) ^ k or r[1] + (r[2] - r[1]) * k
    if id == "rot" and math.abs(art.rot) < 4 then
        art.rot = 0
    end
end
function art.hit() -- what the pointer is on
    for _, b in ipairs(art.boxes) do
        if mouse.x >= b[1] and mouse.x < b[1] + b[3] and mouse.y >= b[2] and mouse.y < b[2] + b[4] then
            return b
        end
    end
    return nil
end
function art.lift()
    art.fresh.x = nil
    if art.pen then
        art.pen = false
        cmd({ act = "pen", on = 0 })
    end
end
function art.press()
    local t = {
        act = "pen", on = 1, x = mouse.x - Draw.width() / 2, y = mouse.y - 540, tool = art.tool, r = art.size / 2, gap = art.gap, a = art.alpha,
        c = art.PALETTE[art.colour][1], shape = art.shape - 1,
    }
    if art.tool == 4 then
        local p = art.pack()
        if p == nil then
            return
        end
        t.n, t.rot, t.own = p.list[art.design].n, art.rot, art.own and 1 or 0
    end
    -- The plugin's answer comes a frame or two later: until then the line goes on here, or it would trail behind the pointer
    local fresh = art.fresh
    if art.pen and art.on and art.tool == 1 and art.shape ~= art.SPRAY and fresh.x ~= nil then
        fresh[#fresh + 1] = { t.x, t.y, t.r, paint(t.c), 3, fresh.x, fresh.y }
    end
    fresh.x, fresh.y = t.x, t.y
    art.pen = true
    cmd(t)
end
function art.keys(t, dt)
    local edge = art.edge()
    if device == 0 then
        mouse.x, mouse.y = clamp(mouse.x + news.x, 0, Draw.width() - 1), clamp(mouse.y + news.y, 0, 1079)
    else -- everything on the panel is reached with the buttons
        mouse.x, mouse.y = clamp(mouse.x + news.x, 8, edge - 8), clamp(mouse.y + news.y, 8, 1071)
    end
    if news.w ~= 0 then
        art.size = clamp(art.size * 1.12 ^ news.w, 1, 300)
    end
    local down = now.SPACE or device == 0 and now.LMB or device ~= 0 and now.RETURN
    if art.drag ~= nil then
        if now.LMB then
            return art.slide(art.drag)
        end
        art.drag = nil
    end
    if art.pen then
        if down then
            return art.press()
        end
        return art.lift()
    end
    if hit.LMB and mode_age > 0.3 then
        local b = art.hit()
        if b ~= nil then
            if art.SLIDERS[b[5]] ~= nil then
                art.row, art.drag = b[5], b[5]
                return art.slide(b[5])
            elseif b[5] == "tool" then
                art.set_tool(b[6])
            elseif b[5] == "shape" then
                art.shape = b[6]
            elseif b[5] == "colour" then
                art.set_colour(b[6])
            elseif b[5] == "design" then
                art.design = b[6]
            elseif b[5] == "turn" then
                t.srot = b[6]
            elseif b[5] ~= "none" then
                art.step(b[5], b[6] or 0)
            end
            return
        end
    end
    if hit.BACK then
        if art.n == 0 or sure("discard") then
            cmd({ act = "back" })
        end
        return
    end
    if mode_age > 0.3 and down and mouse.x < edge and (hit.SPACE or hit.LMB or hit.RETURN) then
        return art.press()
    end
    for i = 1, #art.TOOLS do
        if hit[tostring(i)] then
            art.set_tool(i)
        end
    end
    if hit.X or now.LCTRL and again.Z then art.step("undo", 1) end
    if now.LCTRL and again.Y then art.step("redo", 1) end
    if now.LCTRL then
        t.zoom, t.szoom = 0, 0
    end
    if device == 0 then
        t.x, t.y, t.rot = axis(long, "A", "D"), axis(long, "S", "W"), axis(long, "Q", "E")
        t.sx, t.sy, t.srot = axis(hit, "A", "D"), axis(hit, "S", "W"), axis(hit, "Q", "E")
        if again.F or again.R then art.step("size", again.R and 1 or -1) end
        if hit.G then art.step("part", 1) end
        if hit.RETURN then
            return art.step("save", 1)
        end
    elseif hit.Q or hit.E then
        art.set_tool(art.tool + (hit.E and 1 or -1))
    end
    local rows, at = art.rows(), 1
    for i, id in ipairs(rows) do
        at = id == art.row and i or at
    end
    if again.UP then art.row = rows[(at - 2) % #rows + 1] end
    if again.DOWN then art.row = rows[at % #rows + 1] end
    if art.row == "zoom" then
        t.zoom, t.szoom = clamp(t.zoom + axis(long, "LEFT", "RIGHT"), -1, 1), clamp(t.szoom + axis(hit, "LEFT", "RIGHT"), -1, 1)
    elseif again.LEFT or again.RIGHT then
        local by = again.RIGHT and 1 or -1
        if art.row ~= "save" and art.row ~= "undo" and art.row ~= "redo" or hit.LEFT or hit.RIGHT then
            art.step(art.row, by)
        end
    end
end

function art.box(x, y, w, h, id, val)
    art.boxes[#art.boxes + 1] = { x, y, w, h, id, val }
end
function art.head(text, y, value) -- a section
    local x = art.edge()
    Draw.rect(x + 12, y, art.RW - 24, 34, TAB)
    title(text, x + 24, y + 9, 17, TEXT)
    if value ~= nil then
        put(value, x + art.RW - 24, y + 10, { cap = 14.5, color = MUTED, align = "right", max = 230 })
    end
end
function art.slider(id, y)
    local x, r, v, on = art.edge(), art.SLIDERS[id], art[id], art.row == id
    local k = r[3] and math.log(v / r[1]) / math.log(r[2] / r[1]) or (v - r[1]) / (r[2] - r[1])
    local tx, tw = x + art.TRACK[1], art.TRACK[2]
    if on then
        Draw.rect(x + 12, y + 4, 4, 28, PINK)
    end
    put(art.NAMES[id], x + 24, y + 11, { cap = 15, color = on and TEXT or MUTED })
    Draw.rect(tx, y + 8, tw, 20, TRACK)
    if k * tw >= 1 then
        Draw.rect(tx, y + 8, clamp(k, 0, 1) * tw, 20, PINK)
    end
    put(id == "rot" and string.format("%.0f°", v + 0.0) or id == "size" and string.format("%.0f", v + 0.0) or string.format("%.2f", v), x + art.RW - 24, y + 11, { cap = 15, align = "right" })
    art.box(tx - 8, y, tw + 16, 36, id)
end
function art.draw_stencils(y)
    local x, p = art.edge(), art.pack()
    art.head("Stencils", y, p ~= nil and p.name or nil)
    if p == nil then
        return
    end
    local from = math.floor((art.design - 1) / art.STENCILS) * art.STENCILS
    for i = 1, math.min(art.STENCILS, #p.list - from) do
        local cx, cy = x + 20 + (i - 1) % 4 * 93, y + 46 + math.floor((i - 1) / 4) * 93
        if from + i ~= art.design then
            card(p.list[from + i].n, cx, cy, 84, false)
        end
        art.box(cx, cy, 84, 84, "design", from + i)
    end
    local at = art.design - from
    card(p.list[art.design].n, x + 20 + (at - 1) % 4 * 93, y + 46 + math.floor((at - 1) / 4) * 93, 84, true)
    y = y + 46 + 4 * 93 + 4
    for i, b in ipairs({ { "pack", "Pack" }, { "page", "Page" } }) do
        local bx, on = x + 20 + (i - 1) * 186, art.row == b[1]
        Draw.rect(bx, y, 177, 40, on and PINK or TAB)
        Draw.icon("arrow_left", bx + 6, y + 6, 28, 28, on and INK or TEXT)
        Draw.icon("arrow_right", bx + 143, y + 6, 28, 28, on and INK or TEXT)
        put(b[2], bx + 88, y + 13, { cap = 15, align = "center", color = on and INK or TEXT })
        art.box(bx, y, 88, 40, b[1], -1)
        art.box(bx + 88, y, 89, 40, b[1], 1)
    end
end
function art.draw_colours(y)
    local x, chosen = art.edge(), art.PALETTE[art.colour]
    art.head("Colour", y, BOTTLES[chosen[2]][1] .. ", " .. (kit.ink[chosen[2]] or 0) .. " left")
    local cw, ch = 90, 42
    local function cell(i)
        return x + 20 + (i - 1) % 4 * (cw + 2), y + 46 + math.floor((i - 1) / 4) * (ch + 2)
    end
    for i, c in ipairs(art.PALETTE) do
        local cx, cy = cell(i)
        if i ~= art.colour then
            if i == 1 then -- nearly the colour of the panel
                Draw.rect(cx, cy, cw, ch, TRACK)
                Draw.rect(cx + 1, cy + 1, cw - 2, ch - 2, paint(c[1]))
            else
                Draw.rect(cx, cy, cw, ch, paint(c[1]))
            end
        end
        if (kit.ink[c[2]] or 0) <= 0 then -- its bottle is empty
            Draw.rect(cx + cw - 22, cy + ch / 2 - 2, 14, 4, { 249, 249, 249, 0.75 })
        end
        art.box(cx, cy, cw + 2, ch + 2, "colour", i)
    end
    local cx, cy = cell(art.colour)
    Draw.rect(cx - 5, cy - 5, cw + 10, ch + 10, art.row == "colour" and PINK or TEXT)
    Draw.rect(cx - 1, cy - 1, cw + 2, ch + 2, INK)
    Draw.rect(cx + 1, cy + 1, cw - 2, ch - 2, paint(chosen[1]))
end
function art.ink(w) -- { x, y, half as wide, colour, _, from x, from y }: a round end and the straight piece before it
    local d, x, y = math.max(2, w[3] * 2), Draw.width() / 2 + w[1], 540 + w[2]
    Draw.shape("circle", x - d / 2, y - d / 2, d, d, w[4])
    if w[6] == nil then
        return
    end
    local fx, fy = Draw.width() / 2 + w[6], 540 + w[7]
    local long = math.sqrt((x - fx) ^ 2 + (y - fy) ^ 2)
    if Draw.backend() == "game" then
        if long > 0.5 then
            Draw.line(fx, fy, x, y, d, w[4])
        end
        return
    end
    local n = math.min(12, math.ceil(long / math.max(1, d * 0.3))) -- only the game turns a piece
    for i = 1, n - 1 do
        Draw.shape("circle", fx + (x - fx) * i / n - d / 2, fy + (y - fy) * i / n - d / 2, d, d, w[4])
    end
end
function art.draw()
    local x = art.edge()
    art.boxes = {}
    -- On the skin: what is not in its picture yet, and the brush
    Draw.clip({ 0, 0, x, 1080 })
    for i = math.max(1, #art.wet - 49), #art.wet do -- the game draws few things in a frame, and the panel needs its share
        art.ink(art.wet[i])
    end
    for i = #art.fresh, 1, -1 do
        local w = art.fresh[i]
        art.ink(w)
        w[5] = w[5] - 1
        if w[5] <= 0 then
            table.remove(art.fresh, i)
        end
    end
    local on_skin = mouse.x < x and (device ~= 0 or art.hit() == nil) and not now.RMB
    if on_skin and mouse.y > 0 then
        local d = math.max(7, art.size)
        if art.tool == 4 and not art.pen then
            local p = art.pack()
            if p ~= nil then
                preview(p.list[art.design].n, mouse.x - d / 2, mouse.y - d / 2, d)
                local a = math.rad(art.rot) -- its up
                Draw.shape("circle", mouse.x + math.sin(a) * d * 0.56 - 5, mouse.y - math.cos(a) * d * 0.56 - 5, 10, 10, PINK)
            end
        elseif art.tool == 1 or art.tool == 2 then
            Draw.shape("ring", mouse.x - d / 2 - 1, mouse.y - d / 2 - 1, d + 2, d + 2, SHADE)
            Draw.shape("ring", mouse.x - d / 2, mouse.y - d / 2, d, d, art.tool == 2 and PINK or TEXT)
        else
            glyph(art.TOOLS[art.tool], mouse.x - 3, mouse.y - 31, 34)
        end
    end
    Draw.clip(nil)
    -- Top left
    for i, b in ipairs({ { "undo", art.n > 0 }, { "redo", art.back > 0 }, { "view", true }, { "hair", true }, { "part", true, "body" }, { "turn", true, "turn_l", -1 }, { "turn", true, "turn_r", 1 } }) do
        local bx, on = 24 + (i - 1) * 60, art.row == b[1]
        Draw.rect(bx, 24, 52, 52, on and PINK or PANEL_INK)
        glyph(b[3] or b[1], bx + 10, 34, 32, not b[2] and TRACK or on and INK or TEXT)
        art.box(bx, 24, 52, 52, b[1], b[4])
    end
    -- The panel
    Draw.rect(x, 0, art.RW, 1080, PANEL_INK)
    art.head("Tools (experimental)", 24, art.TOOL_NAMES[art.tool])
    for i, name in ipairs(art.TOOLS) do
        local bx, on = x + 30 + (i - 1) * 70, i == art.tool
        if on then
            Draw.shape("circle", bx - 2, 68, 60, 60, art.row == "tool" and PINK or TEXT)
        end
        glyph(name, bx + 11, 81, 34, on and INK or TEXT)
        art.box(bx - 6, 64, 68, 66, "tool", i)
    end
    local y = 146
    if art.tool ~= 3 then
        art.head("Brush", y)
        if art.tool <= 2 then
            for i, name in ipairs(art.SHAPES) do
                local bx = x + art.RW - 142 + (i - 1) * 42
                if i == art.shape then
                    Draw.rect(bx, y, 38, 34, art.row == "shape" and PINK or TRACK)
                end
                glyph(name, bx + 7, y + 5, 24)
                art.box(bx, y, 42, 34, "shape", i)
            end
        end
        y = y + 40
        for _, id in ipairs(art.ROWS[art.tool]) do
            if art.SLIDERS[id] ~= nil then
                art.slider(id, y)
                y = y + 38
            end
        end
        y = y + 8
    end
    if art.tool == 4 then
        put("My colour", x + 24, y + 11, { cap = 15, color = art.row == "own" and TEXT or MUTED })
        if art.row == "own" then
            Draw.rect(x + 12, y + 4, 4, 28, PINK)
        end
        glyph(art.own and "on" or "off", x + art.RW - 84, y + 3, 30)
        Draw.rect(x + art.RW - 120, y + 5, 26, 26, paint(art.PALETTE[art.colour][1]))
        art.box(x + 12, y, art.RW - 24, 36, "own")
        art.draw_stencils(y + 46)
    elseif art.tool ~= 2 then
        art.draw_colours(y)
    end
    local on = art.row == "save"
    Draw.rect(x + 12, 900, art.RW - 24, 56, on and PINK or art.n > 0 and TEXT or TRACK)
    title("Save and exit", x + art.RW / 2, 919, 20, (on or art.n > 0) and INK or TEXT, "center")
    art.box(x + 12, 900, art.RW - 24, 56, "save")
    local gone = ask > 0 and ask_for == "discard"
    if art.row == "zoom" then
        put("Zoom", x + art.RW / 2, 872, { cap = 15, align = "center", color = PINK })
    end
    art.box(x, 0, art.RW, 1080, "none")
    local l = { { "pen", ({ "DRAW", "ERASE", "PICK", "STAMP", "FILL" })[art.tool] }, { "spin", "ROTATE" }, { "near", "ZOOM" }, { "brush", "SIZE" }, { "alt", "UNDO" } }
    if device == 0 then
        table.insert(l, 3, { "pan", "MOVE" })
        table.insert(l, 6, { "ok", "SAVE" })
    else
        l[3] = { "rows", "SELECT" }
        table.insert(l, 4, { "change", "CHANGE" })
        table.insert(l, 5, { "turn", "TOOL" })
    end
    l[#l + 1] = { "back", gone and "AGAIN" or "CANCEL", gone and PINK or nil }
    if x < 1300 then -- a narrow screen: in two lines
        hints({ l[1], l[2], l[3], l[4] }, x - 24, 50)
        hints({ table.unpack(l, 5) }, x - 24)
    else
        hints(l, x - 24)
    end
    if mouse.x >= x or device == 0 and art.hit() ~= nil then
        glyph("pointer", mouse.x - 5, mouse.y - 3, 38)
    end
end
vise.events.on("nosee_ink:art", function(p)
    if type(p) ~= "table" then
        return
    end
    art.n, art.back = tonumber(p.n) or 0, tonumber(p.back) or 0
    local c = tonumber(p.c) or -1
    for i, k in ipairs(art.PALETTE) do
        if k[1] == c then
            art.set_colour(i)
        end
    end
end)
vise.events.on("nosee_ink:wet", function(p)
    art.wet = {}
    art.on = type(p) == "table" and tonumber(p.on) == 1
    if type(p) == "table" and type(p.t) == "string" then
        for x, y, r, c, on in string.gmatch(p.t, "(%-?[%d%.]+) (%-?[%d%.]+) ([%d%.]+) (%d+) (%d)") do
            local w, last = { tonumber(x), tonumber(y), tonumber(r), paint(tonumber(c)) }, art.wet[#art.wet]
            if on == "1" and last ~= nil then
                w[6], w[7] = last[1], last[2]
            end
            art.wet[#art.wet + 1] = w
        end
    end
end)

-- Placing ------------------------------------------------------------------------------

local function num(k)
    return view ~= nil and tonumber(view[k]) or 0
end
local ROWS = { "design", "part", "size", "wide", "tall", "angle", "ink", "tint", "mirror", "wrap", "areas", "zoom", "hair" }
local ROW_NAMES = { design = "Design", part = "Body part", size = "Size", wide = "Width", tall = "Length", angle = "Angle", ink = "Opacity", tint = "Colour", mirror = "Mirror", wrap = "Wrap limb", areas = "Areas", zoom = "Zoom", hair = "Hair" }
-- What a colour can be changed to; -1: as the design is. The black is the mod's own tattoo black.
local TINTS = {
    { "Original", -1 }, { "Black", 0x000000 }, { "Grey", 0x6E6E73 }, { "White", 0xF0F0F0 }, { "Brown", 0x5E3418 }, { "Dark red", 0x7A0C12 },
    { "Red", 0xC8141C }, { "Orange", 0xE8661A }, { "Gold", 0xC8922A }, { "Yellow", 0xF2C81E }, { "Lime", 0x86BE28 }, { "Green", 0x1E8C3A },
    { "Dark green", 0x0E4A26 }, { "Teal", 0x0E8080 }, { "Light blue", 0x4AA8E0 }, { "Blue", 0x1E50C8 }, { "Navy", 0x14245E }, { "Purple", 0x6A28A8 },
    { "Magenta", 0xB41E8C }, { "Pink", 0xF07AA8 },
}
local function tint_of(now) -- its place in TINTS
    for i, t in ipairs(TINTS) do
        if t[2] == (now or -1) then
            return i
        end
    end
    return 1
end
local function shown_tint(at) -- of one colour; of all of them only if they are alike
    if at > 0 then
        return tint_of(inks.list[at] ~= nil and inks.list[at].now or nil)
    end
    local i = tint_of(inks.list[1].now)
    for _, k in ipairs(inks.list) do
        if tint_of(k.now) ~= i then
            return 0
        end
    end
    return i
end
local function swatch(x, y, w, h, c)
    Draw.rect(x, y, w, h, EDGE)
    Draw.rect(x + 2, y + 2, w - 4, h - 4, paint(c))
end
local function draw_inks()
    local x0, x1, PITCH = X0, PLACE_W - X0, 58
    Draw.rect(0, 0, PLACE_W, 1080, PANEL_INK)
    title("Colour", x0, 42, 33, TEXT)
    rule(x0, 94, x1 - x0)
    local y = 118
    for i = #inks.list > 1 and 0 or 1, #inks.list do
        local on, k, t = i == inks.at, inks.list[i], shown_tint(i)
        local mid, color = y + PITCH / 2, on and INK or TEXT
        if on then
            bar(x0, y, x1 - x0, PITCH - 1)
        elseif i ~= inks.at - 1 then
            Draw.rect(x0, y + PITCH - 1, x1 - x0, 1, LINE)
        end
        put(i == 0 and "All colours" or #inks.list == 1 and "Colour" or "Colour " .. i, x0 + 16, mid - CAP / 2, { color = color })
        if k ~= nil then -- what it was and what it is
            swatch(x0 + 168, mid - 15, 30, 30, k.was)
            if k.now ~= nil then
                swatch(x0 + 206, mid - 15, 30, 30, k.now)
            end
        end
        Draw.icon("arrow_right", x1 - 35, mid - 14, 28, 28, color)
        Draw.icon("arrow_left", x1 - 72, mid - 14, 28, 28, color)
        put(t == 0 and "Mixed" or TINTS[t][1], x1 - 84, mid - CAP / 2, { color = color, align = "right" })
        y = y + PITCH
    end
    -- All there is to choose from, the chosen one framed
    y = y + 34
    local CELL, STEP, chosen = 70, 81, shown_tint(inks.at)
    for i, t in ipairs(TINTS) do
        local x, top = x0 + (i - 1) % 6 * STEP, y + math.floor((i - 1) / 6) * STEP
        if i == chosen then
            Draw.rect(x - 5, top - 5, CELL + 10, CELL + 10, PINK)
        end
        if t[2] >= 0 then
            swatch(x, top, CELL, CELL, t[2])
        else -- the design's own
            Draw.rect(x, top, CELL, CELL, EDGE)
            Draw.rect(x + 2, top + 2, CELL - 4, CELL - 4, CARD_ON)
            local from, to = inks.at == 0 and 1 or inks.at, inks.at == 0 and #inks.list or inks.at
            local w = (CELL - 16) / (to - from + 1)
            for n = from, to do
                Draw.rect(x + 8 + (n - from) * w, top + 8, w, CELL - 16, paint(inks.list[n].was))
            end
        end
    end
    hints({ { "rows", "SELECT" }, { "change", "COLOUR" }, { "alt", "ORIGINAL" }, { "back", "CLOSE" } })
end
-- The game draws 400 pieces a frame at most, a letter being one: so this list takes the place of the
-- panel and shows a part of itself.
local function draw_areas()
    local x0, x1, PITCH, ROOM = X0, PLACE_W - X0, 46, 17
    Draw.rect(0, 0, PLACE_W, 1080, PANEL_INK)
    title("Body areas", x0, 42, 33, TEXT)
    rule(x0, 94, x1 - x0)
    local rows, at = {}, 1
    for i, n in ipairs(areas.list) do
        if i == 1 and areas.lies > 0 then
            rows[1] = { text = "The tattoo is here" }
        elseif i == areas.lies + 1 then
            rows[#rows + 1] = { text = "Other areas" }
        end
        rows[#rows + 1] = { n = n, here = i <= areas.lies }
        if n == areas.at then
            at = #rows
        end
    end
    local first = clamp(at - math.floor(ROOM / 2), 1, math.max(1, #rows - ROOM + 1))
    for k = first, math.min(#rows, first + ROOM - 1) do
        local r, y = rows[k], 112 + (k - first) * PITCH
        local mid = y + PITCH / 2
        if r.text ~= nil then
            put(r.text, x0, mid - 4, { cap = 15.5, color = MUTED })
        else
            local on, shown = k == at, not areas.hide[r.n]
            local color = on and INK or r.here and TEXT or MUTED
            if on then
                bar(x0, y, x1 - x0, PITCH - 1)
            elseif k ~= at - 1 then
                Draw.rect(x0, y + PITCH - 1, x1 - x0, 1, LINE)
            end
            put(areas.names[r.n], x0 + 16, mid - CAP / 2, { color = color, max = 210 })
            glyph(shown and "on" or "off", x1 - 78, mid - 16, 32)
            put(shown and "On" or "Off", x1 - 92, mid - CAP / 2, { color = color, align = "right" })
        end
    end
    if #rows > ROOM then
        local all = ROOM * PITCH
        Draw.rect(PLACE_W - 16, 112 + all * (first - 1) / #rows, 6, all * ROOM / #rows, THUMB)
    end
    hints({ { "rows", "SELECT" }, { "toggle", "ON / OFF" }, { "back", "CLOSE" } })
end
-- Small arrows for the ends that move, from x on
local function ends(x, mid, tall, way, color)
    for _, to in ipairs({ -1, 1 }) do
        if way == 0 or way == to then
            local cx = way == 0 and x + (to > 0 and 25 or 7) or x + 7
            for i = 0, 4 do -- from the tip to the foot
                if tall then
                    Draw.rect(cx - 1.5 * i - 1, mid - to * (6 - 3 * i) - 1.5, 3 * i + 2, 3, color)
                else
                    Draw.rect(cx + to * (6 - 3 * i) - 1.5, mid - 1.5 * i - 1, 3, 3 * i + 2, color)
                end
            end
        end
    end
end
local function draw_place()
    if areas.open then
        return draw_areas()
    elseif inks.open then
        return draw_inks()
    end
    local W, PITCH = PLACE_W, 36
    local x1 = W - X0
    Draw.rect(0, 0, W, 1080, PANEL_INK)
    title(num("edit") ~= 0 and "Adjust tattoo" or "Place tattoo", X0, 42, 33, TEXT)
    rule(X0, 94, W - 2 * X0)
    local n = view ~= nil and tonumber(view.n) or -1
    local at = by_n[n]
    local name = at ~= nil and at[1].list[at[2]].title or edited ~= nil and edited.title or ""
    Draw.rect(X0, 118, 150, 150, CARD_ON)
    preview(at ~= nil and n or edited ~= nil and edited.n or -1, X0 + 6, 124, 138)
    title(name, X0 + 172, 128, 25, TEXT, nil, x1 - X0 - 172)
    if num("bad") ~= 0 then
        glyph("warn", X0 + 172, 170, 30)
        put("Does not fit here", X0 + 212, 176, { color = WARN, max = x1 - X0 - 212 })
    elseif areas.lies > 0 and areas.seen == 0 then
        glyph("warn", X0 + 172, 170, 30)
        put("Switched off here", X0 + 212, 176, { color = WARN, max = x1 - X0 - 212 })
    else
        put(at ~= nil and at[1].name or "", X0 + 172, 176, { color = MUTED, max = x1 - X0 - 172 })
    end
    local need = num("need")
    if need ~= 0 then
        local names = {}
        for i, b in ipairs(BOTTLES) do
            if math.floor(need / 2 ^ (i - 1)) % 2 == 1 then
                names[#names + 1] = b[1]
            end
        end
        put("No ink: " .. table.concat(names, ", "), X0 + 172, 250, { cap = 15.5, color = WARN, max = x1 - X0 - 172 })
    elseif kit.partner then
        put("Your own ink", X0 + 172, 250, { cap = 15.5, color = MUTED })
    elseif num("edit") == 0 then
        put("Price: " .. money.text(num("price")), X0 + 172, 250, { cap = 15.5, color = PINK })
    end
    local auto = num("auto") ~= 0
    local w = button("view", X0 + 172, 214, 30)
    put(auto and "Auto camera: On" or "Auto camera: Off", X0 + 182 + w, 220, { color = auto and PINK or TEXT, max = x1 - X0 - 182 - w })
    local y0 = 292
    for i, id in ipairs(ROWS) do
        local y, on = y0 + (i - 1) * PITCH, i == row_at
        local mid, color = y + PITCH / 2, on and INK or TEXT
        if on then
            bar(X0, y, W - 2 * X0, PITCH - 1)
        elseif i ~= row_at - 1 and (id == "part" or id == "tint" or id == "zoom") then
            Draw.rect(X0, y + PITCH - 1, W - 2 * X0, 1, LINE)
        end
        local named = put(ROW_NAMES[id], X0 + 16, mid - CAP / 2, { color = color })
        if pull[id] ~= nil and (on or pull[id] ~= 0) then
            ends(X0 + 30 + named, mid, id == "tall", pull[id], color)
        end
        local right = x1 - 14
        local function words(text, r, max)
            put(text, r, mid - CAP / 2, { color = color, align = "right", max = max })
        end
        local function arrows(text, max)
            Draw.icon("arrow_right", right - 21, mid - 14, 28, 28, color)
            Draw.icon("arrow_left", right - 58, mid - 14, 28, 28, color)
            words(text, right - 70, max)
        end
        local function slider(f, text)
            local w, l = 170, right - 286
            f = clamp(f, 0, 1)
            Draw.rect(l, mid - 7, w, 14, TRACK)
            Draw.rect(l + 1, mid - 6, math.max(1, (w - 2) * f), 12, PINK)
            Draw.rect(clamp(l + (w - 2) * f - 3, l, l + w - 6), mid - 10, 6, 20, EDGE)
            Draw.rect(clamp(l + (w - 2) * f - 3, l, l + w - 6) + 1, mid - 9, 4, 18, PINK)
            words(text, right)
        end
        local function switch(yes)
            glyph(yes and "on" or "off", right - 64, mid - 16, 32)
            words(yes and "On" or "Off", right - 78)
        end
        if id == "design" then
            if at ~= nil and #at[1].list > 1 then
                arrows(at[2] .. " / " .. #at[1].list)
            else
                words("1 / 1", right)
            end
        elseif id == "part" then
            arrows(view ~= nil and type(view.part) == "string" and view.part or "", 250)
        elseif id == "size" then
            local cm = num("size") * 100
            slider(math.log(math.max(cm, 3) / 3) / math.log(55 / 3), string.format("%.1f cm", cm))
        elseif id == "wide" or id == "tall" then -- 0: as the design is; fills from the middle
            local w, l, v = 170, right - 286, clamp(num(id), -1, 1)
            local mark, half = l + w / 2 + (w / 2 - 3) * v, l + w / 2
            Draw.rect(l, mid - 7, w, 14, TRACK)
            if math.abs(mark - half) >= 1 then
                Draw.rect(math.min(mark, half), mid - 6, math.abs(mark - half), 12, PINK)
            end
            Draw.rect(mark - 3, mid - 10, 6, 20, EDGE)
            Draw.rect(mark - 2, mid - 9, 4, 18, PINK)
            words(math.abs(v) < 0.005 and "0" or string.format("%+.2f", v), right)
        elseif id == "angle" then
            arrows(string.format("%.0f°", num("ang") + 0.0))
        elseif id == "ink" then
            slider((num("ink") - 0.1) / 0.9, string.format("%.0f%%", num("ink") * 100))
        elseif id == "tint" then
            Draw.icon("arrow_right", right - 21, mid - 14, 28, 28, color)
            for k, ink in ipairs(inks.list) do
                Draw.rect(right - 30 - (#inks.list - k + 1) * 32, mid - 13, 26, 26, paint(ink.now or ink.was))
            end
        elseif id == "mirror" then
            switch(num("flip") ~= 0)
        elseif id == "wrap" then
            switch(num("wrap") ~= 0)
        elseif id == "areas" then
            local off = 0
            for _ in pairs(areas.hide) do
                off = off + 1
            end
            Draw.icon("arrow_right", right - 21, mid - 14, 28, 28, color)
            words(off == 0 and "All on" or off .. " off", right - 30)
        elseif id == "zoom" then
            local d = clamp(num("dist"), 0.28, 3.2)
            slider(math.log(3.2 / d) / math.log(3.2 / 0.28), string.format("%.1fx", 0.9 / d))
        else
            switch(num(id) ~= 0)
        end
    end
    -- The direct way, without the rows
    title("Controls", X0, 806, 19, TEXT)
    local direct = { { "move", "Move" }, { "turn_cam", "Camera" }, { "size", "Size" }, { "turn", "Rotate" }, { "fast", "Faster" }, { "change", "Change" } }
    if device == 0 then
        direct = { { "move", "Move" }, { "turn_cam", "Camera" }, { "drag", "Drag" }, { "size", "Size" }, { "turn", "Rotate" }, { "near", "Zoom" }, { "fast", "Faster" }, { "change", "Change" } }
    end
    if num("auto") ~= 0 then -- it turns by itself then
        table.remove(direct, 2)
    end
    for i, h in ipairs(direct) do
        local x, y = X0 + (i - 1) % 2 * 252, 842 + math.floor((i - 1) / 2) * 50
        local w = button(h[1], x, y, 34)
        put(h[2], x + math.max(w, 76) + 12, y + 9, { cap = 16.5, color = MUTED })
    end
    local l = { { "ink", num("edit") ~= 0 and "SAVE" or "INK IT" }, { "alt", pull[ROWS[row_at]] ~= nil and "DIRECTION" or "MIRROR" }, { "hair", "HAIR" }, { "back", "CANCEL" } }
    if device == 0 then -- a controller opens it with its row
        table.insert(l, 3, { "areas", "AREAS" })
    end
    hints(l)
end
local function draw_toast(text)
    local tw = put(text, 0, 0, { measure = true }) + 56
    local left = s.mode == PANEL and PW or s.mode == PLACE and PLACE_W or 0
    local wide = s.mode == DRAW and art.edge() or Draw.width()
    local x = left + (wide - left - tw) / 2
    local y = s.mode == DRAW and 100 or 56 -- below the buttons at the top
    Draw.rect(x, y, tw, 56, PANEL_INK)
    Draw.rect(x, y, 4, 56, PINK)
    put(text, x + tw / 2 + 2, y + 28 - CAP / 2, { align = "center" })
end

-- One frame ------------------------------------------------------------------------

local function look(n)
    if n ~= looked then
        looked = n
        cmd({ act = "look", n = n })
    end
end
local function show_item(t) -- scrolls so that the chosen one is seen, with the name of its pack above the first row
    local it = t.items[t.sel]
    if it == nil then
        return
    end
    local top = it.y - (it.d ~= nil and it.i <= COLS and HEAD or 12)
    if t.sel == 1 or it.row == 1 then
        top = 0
    end
    t.to = clamp(t.to or t.scroll, it.y + it.h + 12 - GH, top)
end
local function open_tab(i)
    tab = (i - 1) % #tabs + 1
    ask = 0
end
local function beside(t, down) -- the nearest item in the next row
    local it = t.items[t.sel]
    local best, far = t.sel, nil
    for i, o in ipairs(t.items) do
        if o.row == it.row + (down and 1 or -1) then
            local d = math.abs(o.x + o.w / 2 - it.x - it.w / 2)
            if it.folder then
                d = o.x
            end
            if far == nil or d < far then
                best, far = i, d
            end
        end
    end
    return best
end
local function next_pack(t, by)
    local it = t.items[t.sel]
    local last = nil
    for i = t.sel + by, by > 0 and #t.items or 1, by do
        local o = t.items[i]
        if o.first and o.pack ~= it.pack then
            last = i
            break
        end
    end
    return last or t.sel
end
local function use_item(t)
    local it = t.items[t.sel]
    if it == nil then
        return
    end
    if it.folder then
        say("Folder opened. Behind the game? Alt+Tab")
        cmd({ act = "folder" })
    elseif it.canvas then
        if kit.machine then
            edited = nil
            cmd({ act = "draw" })
        else
            say("You need a tattoo machine first: it is under Supplies")
        end
    elseif it.shop ~= nil then
        local sum = it.shop < 0 and MACHINE or BOTTLE
        if it.shop < 0 and kit.machine then
            say("You have a tattoo machine already")
        elseif not money.enough(sum) then
            say("Not enough money: $" .. sum .. " is needed")
        else
            cmd({ act = "buy", n = it.shop })
        end
    elseif it.d ~= nil then
        edited = nil
        cmd({ act = "pick", n = it.d.n })
    elseif it.r.hash == nil then
        edited = it.r
        cmd({ act = "edit", n = it.r.i, v = mine.v })
    else
        say("In-game tattoos can only be removed")
    end
end
local function panel_mouse(t)
    if now.RMB then
        return false
    end
    if math.abs(news.x) + math.abs(news.y) > 0 then
        mouse.x, mouse.y = clamp(mouse.x + news.x, 0, Draw.width() - 1), clamp(mouse.y + news.y, 0, 1079)
        mouse.moved = (mouse.moved or 0) + math.abs(news.x) + math.abs(news.y)
        if mouse.moved > 6 then
            mouse.on = true
        end
    end
    if not mouse.on then
        return false
    end
    local click = hit.LMB and mode_age > 0.4
    if mouse.x > PW then
        return false
    end
    if news.w ~= 0 then
        t.to = clamp((t.to or t.scroll) - news.w * 110, 0, math.max(0, t.height - GH))
    end
    if mouse.y >= TAB_Y - 4 and mouse.y <= TAB_Y + TAB_H + 4 then
        for _, b in ipairs(tab_box) do
            if click and mouse.x >= b[2] and mouse.x < b[3] then
                open_tab(b[1])
            end
        end
        if click and mouse.x < TABS_L then
            open_tab(tab - 1)
        elseif click and mouse.x > TABS_R then
            open_tab(tab + 1)
        end
        return true
    end
    if mouse.y >= GY and mouse.y < GY + GH then
        for i, it in ipairs(t.items) do
            local y = GY - t.scroll + it.y
            if mouse.x >= it.x and mouse.x < it.x + it.w and mouse.y >= y and mouse.y < y + it.h then
                if t.sel ~= i then
                    t.sel, ask = i, 0
                end
                if click then
                    use_item(t)
                end
            end
        end
    end
    return true
end
local function panel_keys(m, dt)
    local t = find(tab)
    if t == nil then
        return
    end
    if device ~= 0 then
        mouse.on, mouse.moved = false, 0
    end
    if panel_mouse(t) == false and mouse.on and mouse.x > PW then
        m.szoom = clamp(m.szoom + news.w * 3, -5, 5)
    end
    if hit.Q or hit.E then
        return open_tab(tab + (hit.E and 1 or -1))
    end
    if hit.BACK then
        leaving = sure("exit") or leaving
        return
    end
    if device ~= 0 and hit.LSHIFT then
        cmd({ act = "near" })
    end
    if #t.items == 0 then
        return
    end
    local was = t.sel
    if again.A or again.LEFT then t.sel = math.max(1, t.sel - 1) end
    if again.D or again.RIGHT then t.sel = math.min(#t.items, t.sel + 1) end
    if again.W or again.UP then t.sel = beside(t, false) end
    if again.S or again.DOWN then t.sel = beside(t, true) end
    if again.R then t.sel = next_pack(t, 1) end
    if again.F then t.sel = next_pack(t, -1) end
    if t.sel ~= was then
        ask, mouse.on, mouse.moved = 0, false, 0
        show_item(t)
    end
    if hit.RETURN or hit.SPACE then
        use_item(t)
    elseif hit.X and t.items[t.sel].r ~= nil and sure("remove") then
        local r = t.items[t.sel].r
        if r.hash ~= nil then
            cmd({ act = "drop_game", h = r.hash })
        else
            cmd({ act = "drop", n = r.i, v = mine.v })
        end
    end
end
local function open_areas(on)
    areas.open = on and #areas.list > 0
    if areas.open then
        areas.at = areas.list[1]
    end
end
local function area_keys() -- the list is open: the tattoo stays where it is
    if hit.BACK or hit.G then
        return open_areas(false)
    end
    local at = 1
    for i, n in ipairs(areas.list) do
        if n == areas.at then
            at = i
        end
    end
    local by = axis(again, "UP", "DOWN") + axis(again, "W", "S")
    if by ~= 0 then
        areas.at = areas.list[(at - 1 + by) % #areas.list + 1]
    elseif hit.SPACE or hit.RETURN or hit.LEFT or hit.RIGHT then
        local n = areas.at
        local on = areas.hide[n] == true
        if hit.LEFT or hit.RIGHT then
            on = hit.RIGHT == true
        end
        areas.hide[n] = not on or nil
        cmd({ act = "area", n = n - 1, on = on and 1 or 0 })
    end
end
local function open_inks(on)
    inks.open = on and #inks.list > 0
    if inks.open then
        inks.at = 1
    end
end
local function ink_keys()
    if hit.BACK then
        return open_inks(false)
    end
    local first = #inks.list > 1 and 0 or 1
    local by, step = axis(again, "UP", "DOWN") + axis(again, "W", "S"), axis(again, "LEFT", "RIGHT") + axis(again, "A", "D")
    if by ~= 0 then
        inks.at = (inks.at - first + by) % (#inks.list - first + 1) + first
    elseif step ~= 0 or hit.X then
        local i = shown_tint(inks.at)
        i = (hit.X or i == 0 and step < 0) and 1 or (i - 1 + step) % #TINTS + 1
        if step > 0 and shown_tint(inks.at) == 0 then
            i = 2
        end
        local c = TINTS[i][2]
        for n, k in ipairs(inks.list) do -- shown at once; the plugin says the same a moment later
            if inks.at == 0 or inks.at == n then
                k.now = c >= 0 and c or nil
            end
        end
        cmd({ act = "tint", n = inks.at - 1, c = c })
    end
end
local function place_keys(t)
    if inks.open then
        return ink_keys()
    end
    if areas.open then
        return area_keys()
    end
    if hit.G then
        return open_areas(true)
    end
    if again.UP then row_at = (row_at - 2) % #ROWS + 1 end
    if again.DOWN then row_at = row_at % #ROWS + 1 end
    t.x, t.y, t.rot, t.grow = axis(long, "A", "D"), axis(long, "S", "W"), axis(long, "Q", "E"), axis(long, "F", "R")
    t.sx, t.sy, t.srot, t.sgrow = axis(hit, "A", "D"), axis(hit, "S", "W"), axis(hit, "Q", "E"), axis(hit, "F", "R")
    t.fade, t.sfade = 0, 0
    local id, by, step, held = ROWS[row_at], axis(again, "LEFT", "RIGHT"), axis(hit, "LEFT", "RIGHT"), axis(long, "LEFT", "RIGHT")
    if id == "size" then
        t.grow, t.sgrow = clamp(t.grow + held, -1, 1), clamp(t.sgrow + step, -1, 1)
    elseif id == "wide" or id == "tall" then
        t[id], t["s" .. id], t["p" .. id] = held, step, pull[id]
    elseif id == "angle" then
        t.rot, t.srot = clamp(t.rot + held, -1, 1), clamp(t.srot + step, -1, 1)
    elseif id == "ink" then
        t.fade, t.sfade = held, step
    elseif id == "zoom" then
        t.zoom, t.szoom = clamp(t.zoom + held, -1, 1), clamp(t.szoom + step, -1, 1)
    elseif id == "part" and by ~= 0 then
        cmd({ act = "part", d = by })
    elseif id == "design" and by ~= 0 then
        local at = by_n[num("n")]
        if at ~= nil and #at[1].list > 1 then
            cmd({ act = "swap", n = at[1].list[(at[2] - 1 + by) % #at[1].list + 1].n })
        end
    end
    if hit.X and pull[id] ~= nil then -- both ends, the right or lower one, the left or upper one
        local first = id == "wide" and 1 or -1
        pull[id] = pull[id] == 0 and first or pull[id] == first and -first or 0
    elseif hit.X or id == "mirror" and step ~= 0 then
        cmd({ act = "flip" })
    end
    if id == "areas" and step > 0 then
        return open_areas(true)
    end
    if id == "tint" and step > 0 then
        return open_inks(true)
    end
    if id == "wrap" and step ~= 0 then
        cmd({ act = "wrap" })
    end
    if id == "hair" and step ~= 0 then
        cmd({ act = "hair" })
    end
    if mode_age > 0.3 and (hit.SPACE or device ~= 0 and hit.RETURN) then -- a controller's A or cross arrives as RETURN; not with the press that chose the design
        if num("price") > 0 and not money.enough(num("price")) then
            say("Not enough money: this tattoo costs $" .. num("price"))
        else
            cmd({ act = "ok" })
        end
    elseif hit.BACK then
        cmd({ act = "back" })
    end
end
local function session(dt)
    local busy = menu_open or leaving
    mode_age = mode_age + dt
    ask = math.max(0, ask - dt)
    -- "move" also tells the plugin that this script still runs, and how much of the screen the panel covers
    local t = { act = "move", scr = Draw.width(), menu = menu_open and 1 or 0, panel = s.mode == DRAW and -art.RW or s.mode == PLACE and PLACE_W or PW }
    if not busy then
        t.zoom, t.szoom = axis(long, "C", "Z"), axis(hit, "C", "Z")
        t.fast = now.LSHIFT and 1 or 0
        if s.mode == PLACE then
            place_keys(t)
        elseif s.mode == DRAW then
            art.keys(t, dt)
        else
            panel_keys(t, dt)
        end
    end
    cmd(t)
    if busy and s.mode == DRAW then
        art.lift()
    end
    if not busy then
        if hit.V then
            cmd({ act = "view" })
        end
        if hit.H then
            cmd({ act = "hair" })
        end
        if s.mode == PANEL then
            local p = find(tab)
            local r = p ~= nil and p.items[p.sel] ~= nil and p.items[p.sel].r or nil
            look(r ~= nil and r.i or -1)
        else
            looked = -1
        end
    end
    if leaving and not (now.BACK or now.RETURN or now.SPACE) then -- the key must not reach the game
        leaving = false
        cmd({ act = "exit" })
    end
end

-- The counter --------------------------------------------------------------------------
-- Everywhere inside a studio "Get tattooed" and its key stand on the screen, and the key starts it. This needs
-- nothing but the place where the player stands: not the artist, not the game's own list, not what the game focuses,
-- not the other scripts. The key is read in every way there is, each for itself, and one that sees it is enough.
-- What the game refuses for a moment is asked again for a while; what stays refused is said on the screen.
local desk = {
    -- the shop's middle on the floor at the door, its heading, then the whole room: right from, to, into the shop from, to
    shops = { { -1220.1049, 683.7845, 3.3016, 220.177, -2.75, 2.75, 0, 7.4 }, { 1981.1, -150.59, 1.83, 180, -5.3, 5.3, 0, 8.9 } },
    closed = nil, -- why the studios could not be opened: then the place is in front of the door
    CLOSED = { "Its files are missing: run the Nosee Ink setup again", "VISE skips linked folders (symlinks): install to the real folder", "VISE did not load its files: run the setup again", "The path of the launcher folder is too long",
        "Your game folder was not found: write it into nosee_ink/oyun.txt", "It could not be made from your game: the log file says why",
        "vicerpf_mods.dll is missing or older than 0.2.5", "Restart the game once, then it opens",
        "Your launcher is on a drive that GTA VI keeps for itself: move its folder to C:, D:, E: or F:",
        "VISE cannot load files with this launcher: update VISE, or switch Native off in the launcher", "A part of VISE is missing (vise-vfs.asi): install VISE again" },
    at = nil, look = 0, beat = 0, want = 0, again = 0, why = "", up = {}, dumb = 0,
    LOST = "Nosee Ink cannot start: its plugin is not running. Close the game and run the setup again",
}
function desk.place() -- the number of the studio the player is in
    local ped = player()
    if ped == nil then
        return nil
    end
    local ok, x, y, z = call("0x6C660BB25792A0F9", "h,b->v3", ped, true) -- ENTITY::GET_ENTITY_COORDS
    if not ok or type(x) ~= "number" or type(y) ~= "number" or type(z) ~= "number" then
        return nil
    end
    for i, p in ipairs(desk.shops) do
        local c, n, dx, dy = math.cos(math.rad(p[4])), math.sin(math.rad(p[4])), x - p[1], y - p[2]
        local side, deep = dx * c + dy * n, dy * c - dx * n
        local from, to = p[7], p[8]
        if desk.closed then
            from, to = -4, 0.5
        end
        if side > p[5] and side < p[6] and deep > from and deep < to and z - p[3] > -1 and z - p[3] < 2.6 then
            return i
        end
    end
    return nil
end
function desk.phone() -- its owner scrolls with the same button
    local ok, out = pcall(function() return vise.gameui.phone.is_open() end)
    return ok and out == true
end
function desk.fresh(name, down) -- true when it goes down; what was down before does not count
    local up = desk.up[name]
    desk.up[name] = not down
    return down and up == true
end
function desk.pressed() -- by which way, or nil
    local function asks(f, k)
        local ok, v = pcall(function() return vise.input[f](k) end)
        return ok and v == true
    end
    local ok, v = call("0x6A8DA5B50C5DE432", "i32,u32->b", 0, 0x82A9B758) -- PAD::IS_CONTROL_PRESSED, SCRIPT_PAD_RIGHT
    local got = desk.e ~= nil and desk.e_was ~= nil and desk.e > desk.e_was and "plugin" or nil
    local pad = desk.r ~= nil and desk.r_was ~= nil and desk.r > desk.r_was and "plugin pad" or nil
    desk.e_was, desk.r_was = desk.e, desk.r
    local a, b = desk.fresh("key", asks("is_down", "E")), desk.fresh("pad", asks("pad_is_down", "DPAD_RIGHT"))
    local c = desk.fresh("game", ok and v == true and not asks("is_down", "RIGHT") and not asks("is_down", "D"))
    got = got or a and "key" or nil
    pad = pad or b and "pad" or c and "game" or nil
    if got == nil and pad ~= nil and not desk.phone() then
        got = pad
    end
    return got
end
function desk.start(mate) -- mate: on the partner
    desk.mate = mate == true
    desk.want, desk.again, desk.why, desk.put = 8, 0, "", 2
end
function desk.put_away(dt) -- the phone first: its keys would stay on the screen. True while it is still out; after two seconds it starts anyway
    desk.put = (desk.put or 0) - dt
    if desk.put <= 0 or not desk.phone() then
        desk.put = 0
        return false
    end
    if desk.put % 0.4 > 0.25 then -- the game's own key for back, pressed again and again: an open page closes first
        call("0x045C4FA1175DA798", "i32,u32,f32->b", 0, 0x308588E6, 1.0) -- PAD::SET_CONTROL_VALUE_NEXT_FRAME, GAME_MENU_CANCEL
    end
    return true
end
function desk.step(dt)
    if desk.want > 0 then -- on its way
        desk.want, desk.again = desk.want - dt, desk.again - dt
        if s.mode ~= OFF then
            desk.want = 0
        elseif desk.want <= 0 or not heard and desk.want < 5 or string.find(desk.why, "file", 1, true) then
            desk.want = 0
            say(not heard and desk.LOST or desk.why ~= "" and desk.why or "It could not start just now, please try again")
            vise.log("[nosee_ink] dovme baslamadi: " .. toast)
        elseif not desk.put_away(dt) and desk.again <= 0 then
            desk.again = 0.5
            cmd({ act = "enter", partner = desk.mate and 1 or 0 })
        end
        return
    end
    desk.look = desk.look - dt
    if desk.look <= 0 then
        local at = s.mode == OFF and not menu_open and desk.place() or nil
        desk.look = at ~= nil and 0.1 or 0.3
        if at ~= desk.at then
            if at ~= nil and desk.closed then
                say("The studio is closed. " .. (desk.CLOSED[desk.closed] or desk.CLOSED[3]))
            end
            desk.at, desk.up, desk.beat, desk.e, desk.r, desk.e_was, desk.r_was = at, {}, 0, nil, nil, nil, nil
        end
    end
    if desk.at == nil then
        return
    end
    desk.dumb = heard and 0 or desk.dumb + dt
    desk.beat = desk.beat - dt
    if desk.beat <= 0 then
        desk.beat = 0.2
        cmd({ act = "desk" })
    end
    local how = desk.pressed()
    if how ~= nil then
        vise.log("[nosee_ink] tezgah " .. desk.at .. ": basildi, yol " .. how)
        vise.events.emit("nosee_ink:begin", { shop = desk.at }) -- the studio script puts the player on the mat; it starts without that too
        desk.start()
        desk.again, desk.at, desk.look = 0.3, nil, 0
        toast_left = 0
    end
end
function desk.draw() -- small, at the bottom in the middle
    local lost = desk.dumb > 10
    local text = lost and desk.LOST or desk.want > 0 and "One moment" or "Get tattooed"
    local h, gap = 38, 14
    local icon = lost and glyph_size("warn", h) or desk.want > 0 and 0 or button_width("take", h)
    gap = icon > 0 and gap or 0
    local w = icon + gap + put(text, 0, 0, { measure = true }) + 40
    local x, y = (Draw.width() - w) / 2, 880
    Draw.rect(x, y, w, 56, PANEL_INK)
    Draw.rect(x, y + 53, w, 3, PINK)
    if lost then
        glyph("warn", x + 20, y + 8, h)
    elseif icon > 0 then
        button("take", x + 20, y + 8, h)
    end
    put(text, x + 20 + icon + gap, y + 27 - CAP / 2, {})
end
vise.events.on("nosee_ink:stream", function(p) -- see stream_trouble in nosee_ink.cpp
    local why = type(p) == "table" and tonumber(p.why) or 0
    desk.closed = why ~= 0 and why or nil
end)
vise.events.on("nosee_ink:desk", function(k) -- see desk in tuslar.h
    if type(k) == "table" and s.mode == OFF then
        desk.e, desk.r = tonumber(k.e), tonumber(k.r)
        device = tonumber(k.d) or 0
    end
end)

function desk.first(dt) -- installed without the setup program: said once, as soon as the game can be seen
    if desk.told or (desk.closed or 0) < 5 or s.mode ~= OFF or player() == nil then
        return
    end
    desk.wait = (desk.wait or 12) - dt
    if desk.wait <= 0 then
        desk.told = true
        say(desk.closed == 8 and "Nosee Ink is installed. Restart the game once to open the two studios" or "Nosee Ink cannot open its studios. " .. (desk.CLOSED[desk.closed] or desk.CLOSED[3]))
        toast_left = 15
    end
end

local function tick(dt)
    dt = clamp(tonumber(dt) or 0, 0, 0.25)
    read_keys(dt)
    for name, f in pairs({ mark = watch_mark, sheets = tidy_sheets, first = desk.first }) do -- a fault in these must not take the counter away
        local ok, why = pcall(f, dt)
        if not ok and not desk[name] then
            desk[name] = true
            vise.log("[nosee_ink] hata " .. name .. ": " .. tostring(why))
        end
    end
    hello_in = hello_in - dt
    if not heard and hello_in <= 0 then
        hello_in = 1
        cmd({ act = "hello" })
    end
    if want_enter > 0 then
        want_enter = want_enter - dt
        if not menu_open and not (now.BACK or now.RETURN) then
            want_enter = 0
            if want_mate and not near_partner() then
                say("Your partner has to stand next to you")
            else
                desk.start(want_mate)
            end
        end
    end
    toast_left = math.max(0, toast_left - dt)
    desk.step(dt)
    if s.mode ~= OFF then
        session(dt)
        view_age = view_age + dt
        if view ~= nil and view_age < 1 then
            camera(view)
            check_camera(dt)
        end
    end
    -- Only with a Nosee Mod Menu that does not know "nosee:close" yet.
    local text = want_enter > 0 and want_enter < 28.5 and menu_open and "Close the menu with Delete, the tattoo panel will open" or toast_left > 0 and toast or nil
    local counter = s.mode == OFF and not menu_open and (desk.at ~= nil or desk.want > 0)
    if s.mode == OFF and text == nil and not counter then
        return
    end
    Draw.begin_frame(dt)
    Draw.set_alpha(1)
    if s.mode == PANEL and not menu_open then
        draw_panel(dt)
    elseif s.mode == PLACE and not menu_open then
        draw_place()
    elseif s.mode == DRAW and not menu_open then
        art.draw()
    end
    if text ~= nil then
        draw_toast(text)
    end
    if counter then
        desk.draw()
    end
    Draw.end_frame()
end

-- Events ------------------------------------------------------------------------------

vise.events.on("nosee:hello", function()
    send_page()
end)
vise.events.on("nosee:open", function(on)
    menu_open = on == true
end)
vise.events.on("nosee:set", function(e)
    if type(e) ~= "table" or e.page ~= PAGE then
        return
    end
    for _, p in ipairs(STUDIOS) do
        if e.item == p.id then
            return mark(p)
        end
    end
    if not heard then
        return say("The Nosee Ink plugin does not answer")
    end
    if e.item == "fiyat" then
        cmd({ act = "prices", on = kit.prices and 0 or 1 })
    elseif e.item == "yap" or e.item == "partner" then
        want_enter, want_mate = 30, e.item == "partner"
        vise.events.emit("nosee:close", true)
    elseif e.item == "klasor" then
        say("Folder opened. Behind the game? Alt+Tab")
        cmd({ act = "folder" })
    elseif e.item == "geri_al" then
        cmd({ act = "undo" })
    elseif e.item == "sil_mod" then
        cmd({ act = "clear" })
    elseif e.item == "sil_oyun" then
        cmd({ act = "erase_game" })
    elseif e.item == "geri_oyun" then
        cmd({ act = "return_game" })
    end
end)
vise.events.on("nosee_ink:cam", function(v)
    if type(v) == "table" and type(v.px) == "number" and type(v.fx) == "number" and type(v.ux) == "number" then
        view, view_age = v, 0
    end
end)
vise.events.on("nosee_ink:areas", function(a)
    if type(a) ~= "table" or type(a.names) ~= "string" then
        return
    end
    local hide, touch = tonumber(a.hide) or 0, tonumber(a.touch) or 0
    areas.names, areas.hide, areas.list, areas.lies, areas.seen = {}, {}, {}, 0, 0
    local rest = {}
    for name in string.gmatch(a.names, "[^|]+") do
        local n = #areas.names + 1
        areas.names[n] = name
        areas.hide[n] = math.floor(hide / 2 ^ (n - 1)) % 2 == 1 or nil
        if math.floor(touch / 2 ^ (n - 1)) % 2 == 1 then
            areas.lies = areas.lies + 1
            areas.list[areas.lies] = n
            areas.seen = areas.seen + (areas.hide[n] and 0 or 1)
        else
            rest[#rest + 1] = n
        end
    end
    for _, n in ipairs(rest) do
        areas.list[#areas.list + 1] = n
    end
end)
vise.events.on("nosee_ink:keys", function(k)
    if type(k) == "table" and type(k.m) == "number" then
        take_keys(k)
    end
end)
-- Lists come as text in pieces, because VISE drops large events. True and the lines when the last piece is here.
local pieces = {}
local function whole(name, p)
    if type(p) ~= "table" or type(p.text) ~= "string" then
        return false
    end
    local i, of = tonumber(p.i) or 0, tonumber(p.of) or 0
    if i == 1 then
        pieces[name] = { v = p.v, n = 0, lines = {} }
    end
    local g = pieces[name]
    if g == nil or g.v ~= p.v or g.n ~= i - 1 then -- one is missing
        return false
    end
    g.n = i
    for line in string.gmatch(p.text, "[^\n]+") do
        local parts = {}
        for part in string.gmatch(line .. "|", "([^|]*)|") do
            parts[#parts + 1] = part
        end
        g.lines[#g.lines + 1] = parts
    end
    return i == of, g.lines
end
vise.events.on("nosee_ink:designs", function(p)
    local done, lines = whole("designs", p)
    if done then
        s.designs = {}
        for i, l in ipairs(lines) do
            s.designs[i] = { title = l[1], group = l[2] }
        end
        sort_packs()
    end
end)
vise.events.on("nosee_ink:user", function(p) -- see send_user in nosee_ink.cpp
    local done, lines = whole("user", p)
    if not done then
        return
    end
    user = { list = {}, sheets = {}, at = {}, left = 0, wrong = {} }
    for _, l in ipairs(lines) do
        if l[1] == "d" and tonumber(l[2]) ~= nil then
            local n = tonumber(l[2])
            user.at[n] = #user.list
            user.list[#user.list + 1] = { n = n, title = l[3], group = "User>" .. l[4] }
        elseif l[1] == "s" then
            user.sheets[#user.sheets + 1] = { file = l[2], rows = tonumber(l[3]) or 1 }
        elseif l[1] == "w" then
            user.left = tonumber(l[2]) or 0
        elseif l[1] == "p" then
            user.wrong[#user.wrong + 1] = l[2]
        end
    end
    sort_packs()
end)
vise.events.on("nosee_ink:inks", function(p) -- see send_inks in nosee_ink.cpp
    if type(p) ~= "table" or type(p.inks) ~= "string" then
        return
    end
    inks.list = {}
    for was, now in string.gmatch(p.inks, "(%d+):(%-?%d+)") do
        now = tonumber(now) or -1
        inks.list[#inks.list + 1] = { was = tonumber(was) or 0, now = now >= 0 and now or nil }
    end
    if #inks.list == 0 then
        inks.open = false
    end
    inks.at = math.min(inks.at, #inks.list)
end)
vise.events.on("nosee_ink:kit", function(p)
    if type(p) ~= "table" or type(p.b) ~= "string" then
        return
    end
    local was = kit.partner
    kit.machine, kit.prices, kit.partner, kit.ink = tonumber(p.m) == 1, tonumber(p.prices) ~= 0, tonumber(p.partner) == 1, {}
    for n in string.gmatch(p.b, "%d+") do
        kit.ink[#kit.ink + 1] = tonumber(n)
    end
    if was ~= kit.partner then
        build()
        vise.events.emit("nosee_ink:partner", { on = kit.partner }) -- the studio script leaves them alone meanwhile
    end
end)
vise.events.on("nosee_ink:pay", function(p)
    if type(p) == "table" and type(p.sum) == "number" then
        money.pay(p.sum)
    end
end)
vise.events.on("nosee_ink:mine", function(p)
    local done, lines = whole("mine", p)
    if not done then
        return
    end
    mine = { v = tonumber(p.v) or 0, rows = {} }
    local game = {}
    for i, l in ipairs(lines) do
        if l[1] == "g" then
            game[#game + 1] = { n = -1, hash = tonumber(l[2]), title = "In-game tattoo", info = l[3] ~= "" and l[3] or "Body" }
        else -- the newest first
            table.insert(mine.rows, 1, { i = i - 1, n = tonumber(l[1]) or -1, title = l[2], info = string.format("%s,  %.1f cm", l[3], (tonumber(l[4]) or 0) * 100) })
        end
    end
    for _, g in ipairs(game) do
        mine.rows[#mine.rows + 1] = g
    end
    ask, looked = 0, -2
    build()
end)
vise.events.on("nosee_ink:state", function(p)
    if type(p) ~= "table" then
        return
    end
    heard = true
    local was = s.mode
    s.mode = tonumber(p.mode) or OFF
    if was ~= s.mode then
        mode_age, areas.open, inks.open = 0, false, false
        if s.mode == PLACE then
            row_at, pull.wide, pull.tall = 2, 0, 0
        elseif s.mode == DRAW then
            art.enter()
        end
    end
    s.side = tonumber(p.side) or -1
    s.count, s.erased = tonumber(p.count) or 0, tonumber(p.erased) or 0
    s.note = type(p.note) == "string" and p.note or ""
    if s.note ~= "" and desk.want > 0 and s.mode == OFF then
        desk.why = s.note -- asked again in a moment; said if it stays so
    elseif s.note ~= "" then
        say(s.note)
    end
    if was == OFF and s.mode ~= OFF then
        toast_left, leaving, looked, ask, row_at = 0, false, -1, 0, 2
        money.look()
        mouse.x, mouse.y, mouse.on, mouse.moved = 372, 500, false, 0
        freeze(true)
    elseif was ~= OFF and s.mode == OFF then
        leaving = false
        camera_off()
        freeze(false)
    end
    send_page()
end)
if type(vise.on_unload) == "function" then
    pcall(vise.on_unload, function()
        camera_off()
        freeze(false)
    end)
end

vise.on_tick(tick)
vise.log("[nosee_ink] script ready " .. VERSION)
