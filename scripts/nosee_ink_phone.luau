-- Nosee Ink 0.3.10.3, the phone app: how far the two studios are, which way, and a mark on the map for the chosen one.
-- The tile is on the home screen of the game's own phone. The app is drawn into a picture of its own, which the phone shows
-- in place of its screen; closing gives the phone its screen back. Written in the subset shared by Luau and plain Lua.

local Draw = require("ui_kit_draw")

local W, H = 690, 1206 -- the picture on the phone, in pixels
local FORMAT = 28 -- RGBA, 8 bits each
local SHEET_W, SHEET_H = 1440, 1240 -- telefon.png, see arac/telefon_resmi.py
local K = 1080 / H -- pixels to the units of the drawing kit
local STUDIOS = {
    { name = "NORTHSIDE", info = "Walk-ins welcome", x = -1220.1, y = 683.8, z = 3.3 },
    { name = "BEACHSIDE", info = "Walk-ins welcome", x = 1981.1, y = -150.6, z = 1.8 },
}
local WHITE, PALE, SOFT, FAINT = { 250, 246, 255, 1 }, { 214, 190, 255, 1 }, { 170, 163, 184, 1 }, { 120, 114, 134, 1 }
-- What the phone and the player react to while a phone is out; off while the app shows, or the home screen would move under it.
local PHONE_CONTROLS = {
    0x911CB09E, 0x0DC15ADD, 0x6319DB71, 0x4403F97F, 0xB1DA5574, 0x05CA7C52, 0xAD7FCC5B, 0x1AF81D9E, 0xA65EBAB4, 0x65F9EC5B, 0x82A9B758,
    0xDEB34313, 0x43DBF61F, 0x37933367, 0xC7B5340A, 0x308588E6, 0x22A3B800, 0x156F7119, 0xD596CFB0, 0x771D6E13, 0x7C0162C0, 0x4CF871D0,
    0xD2EE3B1E, 0x82196002, 0x3ABBE990, 0xD25EFDCD, 0xDC264018, 0xDD833287, 0xD2C28BB4, 0xBE354011, 0xCB4E1798, 0x47CD0F3B,
}
local BUTTONS = {
    left = { { "LEFT", "A" }, { "DPAD_LEFT" } },
    right = { { "RIGHT", "D" }, { "DPAD_RIGHT" } },
    ok = { { "RETURN", "LSHIFT", "RSHIFT" }, { "A" } },
    back = { { "BACK", "R" }, { "B" } },
}

local app = { open = false, pick = 1, marked = nil, age = 0, quiet = 0, back_held = false, was = {}, pad = false, pic = nil, metric = true }
local screen = { id = nil, phone = nil, own = nil, on = false, drawn = 0, free_in = nil }
local tile = { ui = nil, id = nil, wait = 3, tries = 0, told = nil }
local seen = { dist = {}, turn = {}, look = 0, clock = "" }

local function call(name, sig, ...)
    return pcall(vise.native.call, name, sig, ...)
end
local function log(text)
    vise.log("[nosee_ink_phone] " .. text)
end
local function me()
    local ok, ped = call("PLAYER::PLAYER_PED_ID", "->h")
    return ok and ped or nil
end

-- The game -------------------------------------------------------------------

local function look_round()
    local ped = me()
    local ok, x, y = false, nil, nil
    if ped ~= nil then
        ok, x, y = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)
    end
    local ok2, _, _, yaw = call("CAMERA::GET_GAMEPLAY_CAM_ROT", "i32->v3", 2)
    for i, s in ipairs(STUDIOS) do
        if ok and type(x) == "number" and type(y) == "number" then
            local dx, dy = s.x - x, s.y - y
            seen.dist[i] = math.sqrt(dx * dx + dy * dy)
            if ok2 and type(yaw) == "number" then -- clockwise from where the camera looks; its yaw is in radians
                seen.turn[i] = math.deg(math.atan2(dx, dy) + yaw) % 360
            end
        end
    end
    local ok3, h = call("CLOCK::GET_CLOCK_HOURS", "->i32")
    local ok4, m = call("CLOCK::GET_CLOCK_MINUTES", "->i32")
    seen.clock = ok3 and ok4 and type(h) == "number" and type(m) == "number" and string.format("%d:%02d", h, m) or ""
    local ok5, metric = call("MISC::SHOULD_USE_METRIC_MEASUREMENTS", "->b")
    app.metric = not ok5 or metric ~= false
    if app.marked ~= nil then -- reached, or taken off on the map by the player
        local ok6, on = call("MAP::IS_WAYPOINT_ACTIVE", "->b")
        if ok6 and on == false then
            app.gone = (app.gone or 0) + 1
            if app.gone >= 3 then
                app.marked = nil
            end
        else
            app.gone = 0
        end
    end
end
local function mark(i)
    if app.marked == i then
        if call("MAP::SET_WAYPOINT_OFF", "->") then
            app.marked = nil
        end
        return
    end
    local s = STUDIOS[i]
    local ok, why = call("HUD::_SET_NEW_WAYPOINT_AT_COORD", "f32,f32,f32,i32->", s.x, s.y, s.z, 0)
    if ok then
        app.marked, app.gone = i, -4 -- the game takes a moment to know its new mark
    else
        log("isaret konamadi: " .. tostring(why))
    end
end

-- Keys and pad ---------------------------------------------------------------

-- A controller VISE does not see is still seen by the game: its own controls are asked then. Keys and the mouse move those
-- as well, so one that goes on while a key is down, or just was, is not the controller.
local CONTROLS = {
    left = { 0x1AF81D9E, 0xAD7FCC5B, 0xA65EBAB4 }, -- SCRIPT_PAD_LEFT, GAME_MENU_LEFT, FRONTEND_LEFT
    right = { 0x82A9B758, 0x65F9EC5B, 0xDEB34313 },
    ok = { 0x37933367, 0x43DBF61F, 0xC7B5340A }, -- SCRIPT_RDOWN, GAME_MENU_ACCEPT, FRONTEND_ACCEPT
    back = { 0x22A3B800, 0x308588E6, 0x156F7119 }, -- SCRIPT_RRIGHT, GAME_MENU_CANCEL, FRONTEND_CANCEL
}
local KEYS = { "UP", "DOWN", "LEFT", "RIGHT", "RETURN", "BACK", "ESCAPE", "SPACE", "TAB", "LSHIFT", "RSHIFT", "LCTRL", "LALT", "PAGEUP", "PAGEDOWN",
    "MOUSE1", "MOUSE2", "MOUSE3", "MOUSE4", "MOUSE5" }
for i = 65, 90 do
    KEYS[#KEYS + 1] = string.char(i)
end
local by_game = { on = false, key = 0 } -- on: VISE sees none; key: seconds a key still counts as down
local function look_for_pad(dt)
    local ok, kind = pcall(function()
        return vise.input.pad_type()
    end)
    by_game.on = not (ok and type(kind) == "string" and kind ~= "none")
    by_game.key = math.max(0, by_game.key - dt)
    if by_game.on then
        for _, k in ipairs(KEYS) do
            local fine, down = pcall(vise.input.is_down, k)
            if fine and down == true then
                by_game.key = 0.5
                break
            end
        end
    end
end
local function held(name)
    local down = false
    for _, k in ipairs(BUTTONS[name][1]) do
        local ok, v = pcall(vise.input.is_down, k)
        if ok and v == true then
            down, app.pad = true, false
        end
    end
    for _, b in ipairs(BUTTONS[name][2]) do
        local ok, v = pcall(vise.input.pad_is_down, b)
        if ok and v == true then
            down, app.pad = true, true
        end
    end
    if not down and by_game.on and by_game.key <= 0 then
        for _, c in ipairs(CONTROLS[name]) do
            local ok, v = call("PAD::IS_CONTROL_PRESSED", "i32,u32->b", 0, c)
            if ok and v == true then
                down, app.pad = true, true
                break
            end
        end
    end
    return down
end
local function pressed(name)
    local now, before = held(name), app.was[name]
    app.was[name] = now
    return now and before == false -- held since before the app opened: not a press
end
local function phone_off()
    for _, c in ipairs(PHONE_CONTROLS) do
        call("PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 0, c, false)
    end
end

-- The picture ----------------------------------------------------------------

local function load_sheet()
    local g = vise.gameui
    if app.pic == nil and type(g) == "table" and type(g.picture_load) == "function" then
        local ok, key, why = pcall(g.picture_load, "nosee_ink/telefon.png", "nosee_ink_telefon")
        if ok and type(key) == "string" then
            app.pic = { key = key, name = "nosee_ink_telefon" }
        else
            log("resim yuklenmedi: " .. tostring(ok and why or key))
        end
    end
    return app.pic ~= nil
end
local function drop_sheet()
    local g = vise.gameui
    if app.pic ~= nil and type(g) == "table" and type(g.picture_release) == "function" then
        pcall(g.picture_release, app.pic.key)
    end
    app.pic = nil
end
local function part(u, v, w, h, x, y, c, x2, y2)
    Draw.image(app.pic, x * K, y * K, (x2 or w) * K, (y2 or h) * K, c, { u / SHEET_W, v / SHEET_H, (u + w) / SHEET_W, (v + h) / SHEET_H })
end
-- cap: height of the capitals in pixels, y: their top
local function text(t, x, y, cap, face, c, align, tracking, width)
    local size, track = Draw.cap_size(cap * K, face), tracking and tracking * K or nil
    x = x * K
    if align == "center" then
        x = x - Draw.measure(t, size, face, track) / 2
    end
    Draw.text(t, x, y * K, { size = size, face = face, color = c, capline = true, tracking = track, max_width = width and width * K or nil })
end
local function distance(d)
    if d == nil then
        return "--", ""
    end
    local small, big, one = "M", "KM", 1000
    if not app.metric then
        d, small, big, one = d * 3.28084, "FT", "MI", 5280
    end
    if d < one * 0.95 then
        return tostring(math.floor(d / 10 + 0.5) * 10), small
    end
    return string.format("%.1f", d / one), big
end
local function draw_app()
    part(0, 0, W, H, 0, 0)
    text(seen.clock, 46, 34, 17, "bold", WHITE)
    text("TATTOO STUDIOS", W / 2, 380, 17, "condensed", PALE, "center", 6)
    for i, s in ipairs(STUDIOS) do
        local on, marked = app.pick == i, app.marked == i
        local left, top = 28 + (i - 1) * 327, 456
        part(700 + (i - 1) * 331, on and 0 or 500, 331, 494, left - 12, top - 12)
        local x, right, middle = left + 24, left + 283, left + 153.5
        text("STUDIO 0" .. i, middle, top + 284, 12, "bold", on and PALE or FAINT, "center", 2)
        text(s.name, middle, top + 308, 28, "condensed", on and WHITE or SOFT, "center", 1)
        Draw.rect(x * K, (top + 354) * K, (right - x) * K, 1, { 214, 190, 255, on and 0.35 or 0.14 })
        local n, unit = distance(seen.dist[i])
        text(n, x, top + 374, 40, "condensed", on and WHITE or SOFT)
        local wide = Draw.measure(n, Draw.cap_size(40 * K, "condensed"), "condensed") / K
        text(unit, x + wide + 10, top + 396, 18, "condensed", on and PALE or FAINT)
        if seen.turn[i] ~= nil and (seen.dist[i] or 0) > 15 then
            local k = math.floor(seen.turn[i] / 20 + 0.5) % 18
            part(1370, k * 64, 64, 64, right - 54, top + 366, on and WHITE or SOFT, 56, 56)
        end
        local line = marked and "On your map" or (seen.dist[i] or 99) <= 15 and "You are here" or s.info
        if marked then
            Draw.shape("circle", x * K, (top + 434) * K, 14 * K, 14 * K, { 168, 108, 255, 1 })
        end
        text(line, marked and x + 24 or x, top + 434, 14, "plain", marked and PALE or on and SOFT or FAINT, nil, nil, 250)
    end
    -- not there yet: it looks switched off and the choice never lands on it
    part(700, 1000, 658, 126, 16, 938, { 255, 255, 255, 0.6 })
    text("CALL AN ARTIST (COMING SOON)", W / 2, 991, 20, "condensed", { 120, 114, 134, 0.8 }, "center", 2)
    -- what the buttons do
    local label = app.marked == app.pick and "Remove mark" or "Mark on map"
    if app.pad then
        local s = 40 * K
        local ok, kind = pcall(vise.input.pad_type)
        local ps = ok and (string.sub(tostring(kind), 1, 2) == "ps" or string.find(tostring(kind), "dual", 1, true) ~= nil)
        if ps then
            part(1370, 1152, 44, 44, 60, 1122, nil, 40, 40)
            part(1370, 1196, 44, 44, 480, 1122, nil, 40, 40)
        else
            Draw.icon("btn_a", 60 * K, 1122 * K, s, s)
            Draw.icon("btn_b", 480 * K, 1122 * K, s, s)
        end
        text(label, 112, 1134, 16, "bold", WHITE)
        text("Back", 532, 1134, 16, "bold", SOFT)
    else
        Draw.round_rect(56 * K, 1120 * K, 96 * K, 44 * K, 12 * K, { 250, 246, 255, 1 })
        text("ENTER", 104, 1135, 14, "bold", { 20, 16, 28, 1 }, "center")
        text(label, 168, 1134, 16, "bold", WHITE)
        Draw.round_rect(472 * K, 1120 * K, 44 * K, 44 * K, 12 * K, { 250, 246, 255, 0.22 })
        text("R", 494, 1135, 14, "bold", WHITE, "center")
        text("Back", 532, 1134, 16, "bold", SOFT)
    end
end

-- The phone's screen ---------------------------------------------------------

local function phone_out()
    local g = vise.gameui
    local p = type(g) == "table" and g.phone or nil
    if type(p) ~= "table" or type(p.is_open) ~= "function" then
        return false
    end
    local ok, v = pcall(p.is_open)
    return ok and v == true
end
local function phone_in_hand()
    local ped = me()
    if ped == nil then
        return nil
    end
    local ok, model = call("MOBILE::_GET_MOBILE_PHONE_MODEL_FOR_PED", "h->u64", ped)
    for _, hand in ipairs({ "RIGHT", "LEFT" }) do
        local ok2, h = call("ENTITY::_GET_ENTITY_ATTACHED_TO_PED_" .. hand .. "_HAND", "h->h", ped)
        if ok and ok2 and type(h) == "string" and vise.native.handle_valid(h) then
            local ok3, m = call("ENTITY::GET_ENTITY_MODEL", "h->u64", h)
            if ok3 and m == model then
                return h
            end
        end
    end
    return nil
end
local function show_on_phone(id)
    call("GRAPHICS::_UPDATE_RENDER_TARGET_ON_ENTITY", "h,i32,i32->i32", screen.phone, 0, id)
end
local function free_screen()
    if screen.id ~= nil then
        call("GRAPHICS::_DEALLOCATE_RENDER_TARGET", "i32->", screen.id)
    end
    screen = { id = nil, phone = nil, own = nil, on = false, drawn = 0, free_in = nil }
    drop_sheet()
end
local function give_back()
    if screen.on and vise.native.handle_valid(screen.phone) then
        show_on_phone(screen.own)
    end
    screen.on = false
    screen.free_in = 0.5 -- the game still draws a frame or two with it
end
local function close(why)
    if app.open then
        app.open, app.quiet = false, 0.3
        app.back_held = why == "geri"
        give_back()
        log("kapandi: " .. why)
    end
end
local function open()
    if app.open then
        return
    end
    if screen.id ~= nil then
        free_screen()
    end
    app.open, app.age, app.was = true, 0, {}
    look_round()
    if (seen.dist[2] or 0) < (seen.dist[1] or 0) then -- the nearer one is chosen first
        app.pick = 2
    else
        app.pick = 1
    end
    if app.marked ~= nil then
        app.pick = app.marked
    end
    log("acildi")
end
local function attach()
    if screen.id == nil then
        local phone = phone_in_hand()
        if phone == nil then
            return app.age > 1.5 and close("telefon elde degil") or nil
        end
        local ok, id = call("GRAPHICS::_ALLOCATE_RENDER_TARGET", "i32,i32,i32,b->i32", W, H, FORMAT, false)
        if not ok or type(id) ~= "number" or id <= 0 then
            return close("cizim yeri alinamadi " .. tostring(id))
        end
        screen.id, screen.phone = id, phone
    elseif screen.drawn >= 3 then
        -- the number of the phone's own screen is not there at once
        local ok, own = call("HUD::_GET_ENTITY_RENDER_TARGET_ID", "h,i32->i32", screen.phone, 0)
        if ok and type(own) == "number" and own > 0 and own ~= screen.id then
            screen.own, screen.on = own, true
            show_on_phone(screen.id)
        elseif app.age > 3 then
            close("telefonun ekrani yok " .. tostring(own))
        end
    elseif app.age > 3 then
        close("cizilemedi")
    end
end
local function paint(dt)
    Draw.begin_frame(dt)
    if Draw.backend() ~= "game" or not load_sheet() then
        Draw.end_frame()
        return
    end
    Draw.set_screen(W, H)
    call("HUD::SET_TEXT_RENDER_ID", "i32->", screen.id)
    local ok, why = pcall(draw_app)
    call("HUD::SET_TEXT_RENDER_ID", "i32->", 0) -- the game's own picture again, whatever happened
    Draw.end_frame()
    if ok then
        screen.drawn = screen.drawn + 1
    else
        close("cizim hatasi " .. tostring(why))
    end
end

-- The tile -------------------------------------------------------------------

local function put_tile(dt)
    if tile.ui ~= nil then
        pcall(tile.ui.update)
    end
    tile.wait = tile.wait - dt
    if tile.id ~= nil or tile.wait > 0 or tile.off then
        return
    end
    -- It never gives up: while the game loads, VISE 0.9.5 and later run this without the game and refuse every try.
    tile.tries = tile.tries + 1
    tile.wait = tile.tries < 30 and 4 or 15
    if tile.ui == nil then
        local ok, ui = pcall(require, "game_ui")
        if not ok or type(ui) ~= "table" or type(ui.phone) ~= "table" then
            tile.off = true
            return log("game_ui yok: " .. tostring(ui))
        end
        tile.ui = ui
        pcall(ui.update)
    end
    local ok, id, why = pcall(tile.ui.phone.app, { id = "nosee_ink", label = "Nosee Ink", icon_path = "nosee_ink/telefon_simge.png", on_open = open })
    if ok and type(id) == "number" then
        tile.id = id
        log("uygulama telefonda")
    else
        local text = tostring(ok and why or id)
        if text ~= tile.told then -- once for each reason
            tile.told = text
            log("uygulama eklenemedi: " .. text)
        end
    end
end

vise.events.on("nosee_ink:begin", function() -- a tattoo starts: the phone goes away, so the page gives its screen back
    close("dovme basliyor")
end)
vise.on_tick(function(dt)
    dt = type(dt) == "number" and dt or 0.016
    put_tile(dt)
    if screen.free_in ~= nil then
        screen.free_in = screen.free_in - dt
        if screen.free_in <= 0 then
            free_screen()
        end
    end
    if not app.open then
        -- the press that closed it must not reach the phone as well
        app.quiet = app.quiet - dt
        if app.back_held then
            look_for_pad(dt)
        end
        app.back_held = app.back_held and held("back")
        if app.quiet > 0 or app.back_held then
            phone_off()
        end
        return
    end
    app.age = app.age + dt
    if not phone_out() then
        return close("telefon kaldirildi")
    elseif screen.phone ~= nil and not vise.native.handle_valid(screen.phone) then
        return close("telefon degisti")
    end
    look_for_pad(dt)
    local left, right, ok, back = pressed("left"), pressed("right"), pressed("ok"), pressed("back") -- before the controls are held back
    phone_off()
    if not screen.on then
        attach()
    end
    if not app.open then
        return
    end
    seen.look = seen.look - dt
    if seen.look <= 0 then
        seen.look = 0.2
        look_round()
    end
    if back then
        return close("geri")
    elseif left ~= right then
        app.pick = left and 1 or 2
    elseif ok and screen.on then
        mark(app.pick)
    end
    if screen.id ~= nil then
        paint(dt)
    end
end)
if type(vise.on_unload) == "function" then
    pcall(vise.on_unload, function()
        app.open = false
        give_back()
        free_screen()
        if tile.ui ~= nil and tile.id ~= nil then
            pcall(tile.ui.phone.remove, "app", tile.id)
        end
    end)
end
log("0.3.10.3 hazir")
