-- Mostima HUD (mods/yui/mostima_hud): Mostima's skills beside the mission's stratagem list (shown with it, as the
-- kits' HUDs do) and her state at the bottom middle (Lock of Shattered Time's charge, the slowed enemies, the held shots),
-- drawn with HD2Runtime's screen overlay (hd2.ui.overlay). Mostima is a HellForge code mod; this reads its state through
-- LuaJIT's ffi (mostima.dll exports mostima_hud_state, layout version 1). Built from the Andoris HUD.
local OWNER = 'mods/yui/mostima_hud'

local sink, sink_tried
local function log(message)
    pcall(print, message)
    if not sink_tried then
        sink_tried = true
        local ok, result = pcall(function() return CowboyBingusModLoader.open_log('MostimaHUD.log') end)
        if ok then sink = result end
    end
    if sink then
        if not pcall(function() sink:write(message .. '\n'); if sink.flush then sink:flush() end end) then sink = nil end
    end
end

local ok, hd2 = pcall(require, 'mods/skyeshade/hd2runtime')
if not ok or type(hd2) ~= 'table' or type(hd2.ui) ~= 'table' or type(hd2.ui.overlay) ~= 'function' then
    log('[Mostima HUD] HD2Runtime with hd2.ui.overlay is not available: no HUD (' .. tostring(hd2) .. ')')
    return
end

local ffi = require('ffi')
pcall(ffi.cdef, [[
typedef struct mosthud1_state { uint32_t version, in_mission; float cd[3], cd_max[3]; uint32_t z_on, x_on, c_on; float z_in, x_charge, x_max, c_in; uint32_t slowed, held; uint32_t keys[3]; char key_label[3][24]; uint32_t wand_casts, wand_held, wand_test; } mosthud1_state;
void *mosthud1_GetModuleHandleA(const char *name) __asm__("GetModuleHandleA");
void *mosthud1_GetProcAddress(void *module, const char *name) __asm__("GetProcAddress");
]])
local k32 = ffi.load('kernel32')

local ELECTRIC, YELLOW, INK, PANEL, TEXT, MUTED = {96, 150, 255}, {200, 220, 255}, {8, 9, 10}, {12, 14, 16}, {240, 243, 245}, {150, 156, 160}
local NAMES = {'ATK UP', 'LOCK OF SHATTERED TIME', 'KEY OF CHRONOLOGY'}

-- the kit, for the shared parts below
local KIT = {name = 'Mostima', id = 'mostima', module = k32.mosthud1_GetModuleHandleA, proc = k32.mosthud1_GetProcAddress}
-- kitbase:bindings.lua begin. Shared by the GFL2 kits' HUDs: written by tools/kitbase_sync.py from kitbase/hud/bindings.lua, so edit
-- it there (the kit names itself in KIT, above).
-------------------------------- GFL2_SHARED: cooldowns while the list is closed, in-game key bindings (same in each kit) --
-- Cooldowns: with the GFL2 KITS HUD option "<Kit>: Always Show Cooldowns" on (the default), the skills on cooldown stay
-- on screen while the stratagem list is closed, each on its own (only the ones recharging), where the list shows them.
-- Key bindings: the three skills are registered with Mod Bindings Menu (Vanilla Plus Megapack: ESC > OPTIONS > the
-- keyboard or controller binding page > MODS) as native game actions, the game's own binding rows (they start unbound:
-- only the menu's fixed slots get keyboard defaults); with every native action taken they fall back to extended bindings
-- (MORE MODS) with the .ini's keys as defaults. Each press is passed to the DLL (<kit>_input); the .ini's keys keep
-- working beside them (a press of both within 0.3 s counts once).
local X = {kit = KIT.name, id = KIT.id, always = true, opt_done = false, opt_wait = 0, bind_done = false, bind_wait = 0,
    ids = {}, prev = {}, labels = {}, beat = 0, label_wait = 0, last_box = nil}
pcall(ffi.cdef, [[
typedef int (*gfl2bind_input)(unsigned int version, int skill);
typedef int (*gfl2bind_key)(unsigned int version, int skill, int *vk, int *mods);
]])
local VK_NAMES = {[0x08] = 'backspace', [0x09] = 'tab', [0x0D] = 'enter', [0x14] = 'caps lock', [0x20] = 'space',
    [0x21] = 'page up', [0x22] = 'page down', [0x23] = 'end', [0x24] = 'home', [0x25] = 'left', [0x26] = 'up',
    [0x27] = 'right', [0x28] = 'down', [0x2D] = 'insert', [0x2E] = 'delete', [0x10] = 'left shift', [0x11] = 'left ctrl',
    [0x12] = 'left alt', [0xA0] = 'left shift', [0xA1] = 'right shift', [0xA2] = 'left ctrl', [0xA3] = 'right ctrl',
    [0xA4] = 'left alt', [0xA5] = 'right alt'}
local VK_MOUSE = {[0x04] = 'middle', [0x05] = 'extra 1', [0x06] = 'extra 2'}
-- the .ini key as a binding default ({button, modifiers} with the engine's names), nil when it has no engine name
local function default_spec(vk, mods)
    local button, device
    if vk >= 0x41 and vk <= 0x5A then button = string.char(vk + 32)
    elseif vk >= 0x30 and vk <= 0x39 then button = string.char(vk)
    elseif vk >= 0x70 and vk <= 0x87 then button = 'f' .. (vk - 0x6F)
    elseif vk >= 0x60 and vk <= 0x69 then button = 'numpad ' .. (vk - 0x60)
    elseif VK_MOUSE[vk] then button, device = VK_MOUSE[vk], 'mouse'
    else button = VK_NAMES[vk] end
    if not button then return nil end
    local m = {}
    if mods % 2 == 1 and button ~= 'left shift' then m[#m + 1] = 'left shift' end
    if math.floor(mods / 2) % 2 == 1 and button ~= 'left ctrl' then m[#m + 1] = 'left ctrl' end
    if math.floor(mods / 4) % 2 == 1 and button ~= 'left alt' then m[#m + 1] = 'left alt' end
    return {{button = button, device = device, modifiers = #m > 0 and m or nil}}
end
local function gfl2_dll(name)
    local module = KIT.module(X.id .. '.dll')
    if module == nil then return nil end
    local p = KIT.proc(module, name)
    return p ~= nil and p or nil
end
-- "<Kit>: Always Show Cooldowns" on the MODS tab (its own GFL2 KITS HUD entry: each kit's own entry is full)
pcall(ffi.cdef, [[
typedef int (*gfl2opt_screen)(unsigned int version);
typedef int (*gfl2opt_get)(const char *name, double *out);
]])
-- the character kits' options screen (HellForge's screens over the game) is there: nothing on the Mod Options Menu,
-- "Always Show Cooldowns" read from the screen's HUD row once a second
local function gfl2_screen()
    if X.screen == nil then
        local sp, gp = gfl2_dll(X.id .. '_options_screen'), gfl2_dll(X.id .. '_option_get')
        if not sp then return false end                             -- its DLL not loaded yet, or from before the screen
        X.screen = ffi.cast('gfl2opt_screen', sp)(1) == 1 and gp ~= nil
        if X.screen then X.get, X.out = ffi.cast('gfl2opt_get', gp), ffi.new('double[1]') end
    end
    return X.screen
end
local function gfl2_options(dt)
    if X.opt_done == 'screen' then
        X.opt_wait = X.opt_wait - dt
        if X.opt_wait > 0 then return end
        X.opt_wait = 1
        if X.get('hud_cooldowns', X.out) == 1 then X.always = X.out[0] ~= 0 end
        return
    end
    if X.opt_done then return end
    X.opt_wait = X.opt_wait - dt
    if X.opt_wait > 0 then return end
    X.opt_wait = 2
    if gfl2_screen() then
        X.opt_done = 'screen'
        log('[' .. X.kit .. ' HUD] the GFL2 Kits HUD rows (cooldowns, the character picker) are on the options screen, not the Mod Options Menu')
        return
    end
    local menu = rawget(_G, 'ModOptionsMenu')
    if not menu or menu.api ~= 1 then return end
    X.opt_done = true
    local id = 'yui.gfl2hud.' .. X.id .. '.cooldowns'
    local ok, why = menu.register_option(id, {type = 'toggle', label = X.kit .. ': Always Show Cooldowns', mod = 'GFL2 Kits HUD',
        mod_id = 'yui.gfl2hud', default = true,
        description = X.kit .. "'s skills on cooldown stay on screen while the stratagem list is closed."})
    if not ok then log('[' .. X.kit .. ' HUD] cooldowns option not added: ' .. tostring(why)) return end
    local saved = menu.get(id)
    if saved ~= nil then X.always = saved and true or false end
    menu.on_change(id, function(value) X.always = value and true or false end)
end
-- the bound keys' names for the list ('CTRL+A'), refreshed once a second
local function binding_label(mbm, id)
    local ok, list = pcall(mbm.binding, id)
    if not ok or type(list) ~= 'table' then return nil end
    local alt = list[1]
    if type(alt) ~= 'table' then return 'UNBOUND' end
    local parts = {}
    for _, m in ipairs(type(alt.modifiers) == 'table' and alt.modifiers or {}) do parts[#parts + 1] = tostring(m):gsub('^left ', ''):gsub('^right ', '') end
    parts[#parts + 1] = tostring(alt.button or '?')
    return string.upper(table.concat(parts, '+'))
end
local function gfl2_bindings(dt)
    if X.bind_done == 'off' then return end
    local mbm = rawget(_G, 'ModBindingsMenu')
    if not X.bind_done then
        X.bind_wait = X.bind_wait - dt
        if X.bind_wait > 0 then return end
        X.bind_wait = 2
        if type(mbm) ~= 'table' or type(mbm.register_binding) ~= 'function' or type(mbm.is_down) ~= 'function' then return end
        if (tonumber(mbm.version) or 0) < 4 then X.bind_done = 'off'; log('[' .. X.kit .. ' HUD] key bindings: Mod Bindings Menu is too old (version ' .. tostring(mbm.version) .. ')') return end
        local ip, kp = gfl2_dll(X.id .. '_input'), gfl2_dll(X.id .. '_key')
        if not ip or not kp then
            if gfl2_dll(X.id .. '_hud_state') then X.bind_done = 'off'; log('[' .. X.kit .. ' HUD] key bindings: this ' .. X.id .. '.dll has none (update it)') end
            return
        end
        X.input = ffi.cast('gfl2bind_input', ip)
        local key = ffi.cast('gfl2bind_key', kp)
        local vk, mods = ffi.new('int[1]'), ffi.new('int[1]')
        for i = 1, 3 do
            local spec = nil
            if key(1, i, vk, mods) == 1 then spec = default_spec(tonumber(vk[0]), tonumber(mods[0])) end
            local id = 'yui.' .. X.id .. '.key' .. i   -- not '.skill': those ids were extended bindings (0.2.6), which stay extended
            local ok, res, why = pcall(mbm.register_binding, id, X.kit .. ': ' .. NAMES[i], nil, {category = X.kit, default = spec})
            if not ok or not res then
                X.bind_done = 'off'
                log('[' .. X.kit .. ' HUD] key bindings: ' .. id .. ' not registered (' .. tostring(ok and why or res) .. '): the .ini keys stay')
                return
            end
            X.ids[i] = id
        end
        X.bind_done = true
        local info = mbm.binding_info and mbm.binding_info(X.ids[1])
        log('[' .. X.kit .. ' HUD] key bindings: registered with Mod Bindings Menu as ' .. tostring(type(info) == 'table' and info.backend or '?') .. ' bindings (the binding pages\' MODS tab); the .ini keys keep working')
    end
    for i = 1, 3 do
        local down = mbm.is_down(X.ids[i]) == true
        if down and not X.prev[i] then X.input(1, i) end
        X.prev[i] = down
    end
    X.beat = X.beat - dt
    if X.beat <= 0 then X.beat = 0.5; X.input(1, 0) end
    X.label_wait = X.label_wait - dt
    if X.label_wait <= 0 then
        X.label_wait = 1
        for i = 1, 3 do X.labels[i] = binding_label(mbm, X.ids[i]) end
    end
end
-- The roster: with two or more character kits installed, an "Active Character" choice on the MODS tab (GFL2 Kits HUD);
-- only the picked kit acts, from the next mission start (kitbase/kb_roster.h). Each HUD passes the pick to its own DLL;
-- every kit reads the same shared answer. One kit alone: no row, it simply acts.
pcall(ffi.cdef, [[
typedef int (*gfl2roster_text)(char *out, int size);
typedef int (*gfl2roster_pick)(const char *id);
]])
local R = {done = false, wait = 0, tries = 0}
local function gfl2_roster(dt)
    if R.done then return end
    R.wait = R.wait - dt
    if R.wait > 0 then return end
    R.wait = 2
    if gfl2_screen() then R.done = true return end                  -- the screen's character column picks
    local menu = rawget(_G, 'ModOptionsMenu')
    if not menu or menu.api ~= 1 then return end
    local tp, pp = gfl2_dll(X.id .. '_roster'), gfl2_dll(X.id .. '_pick')
    if not tp or not pp then R.done = true return end              -- a DLL from before the roster
    local buf = ffi.new('char[1024]')
    local n = ffi.cast('gfl2roster_text', tp)(buf, 1024)
    R.tries = R.tries + 1
    if n < 2 then if R.tries >= 5 then R.done = true end return end  -- alone: nothing to pick
    R.done = true
    local list, active = ffi.string(buf):match('^(.*)|(.*)$')
    local ids, names, default = {}, {}, 1
    for entry in (list or ''):gmatch('[^;]+') do
        local id, name = entry:match('^([^:]+):(.*)$')
        if id then ids[#ids + 1] = id; names[#names + 1] = name; if id == active then default = #ids end end
    end
    if #ids < 2 or #ids > 16 then return end
    local key = 0                                                    -- a short id for this roster (a new kit: a new row)
    for _, id in ipairs(ids) do for c = 1, #id do key = (key * 31 + id:byte(c)) % 2147483647 end end
    local option = 'yui.gfl2hud.character.' .. key
    local ok, why = menu.register_option(option, {type = 'choice', label = 'Active Character', mod = 'GFL2 Kits HUD', mod_id = 'yui.gfl2hud',
        choices = names, default = default,
        description = 'Several character kits are installed: only the picked one acts (keys, body, skills, HUD). Takes effect at the next mission start.'})
    if not ok then log('[' .. X.kit .. ' HUD] roster: the picker row was not added here (' .. tostring(why) .. '): another kit\'s HUD may have it') end
    local pick = ffi.cast('gfl2roster_pick', pp)
    local saved = menu.get(option)
    if type(saved) == 'number' and ids[saved] then pick(ids[saved]) end
    menu.on_change(option, function(value) if ids[value] then pick(ids[value]) end end)
    log('[' .. X.kit .. ' HUD] roster: ' .. #ids .. ' character kits installed: ' .. table.concat(names, ', ') .. '; picked: ' ..
        tostring(names[(type(saved) == 'number' and ids[saved]) and saved or default]))
end
local function gfl2_step(dt)
    local okR, errR = pcall(gfl2_roster, dt)
    if not okR then R.done = true; log('[' .. X.kit .. ' HUD] roster failed: ' .. tostring(errR)) end
    local ok, err = pcall(gfl2_options, dt)
    if not ok then X.opt_done = true; log('[' .. X.kit .. ' HUD] cooldowns option failed: ' .. tostring(err)) end
    ok, err = pcall(gfl2_bindings, dt)
    if not ok then X.bind_done = 'off'; log('[' .. X.kit .. ' HUD] key bindings failed, the .ini keys stay: ' .. tostring(err)) end
end
-- kitbase:bindings.lua end
local SHORT = {'S1', 'S2', 'S3'}

local state, refresh, find_wait = nil, nil, 0
local function find(dt)
    if state ~= nil then refresh() return state end
    find_wait = find_wait - dt
    if find_wait > 0 then return nil end
    find_wait = 2
    local module = k32.mosthud1_GetModuleHandleA('mostima.dll')
    if module == nil then return nil end
    local proc = k32.mosthud1_GetProcAddress(module, 'mostima_hud_state')
    if proc == nil then return nil end
    local fn = ffi.cast('mosthud1_state *(*)(void)', proc)
    local s = fn()
    if s == nil or s.version < 1 then return nil end
    refresh = function() fn() end
    state = s
    log('[Mostima HUD] connected to Mostima')
    return state
end

local function rgba(c, a) return {c[1], c[2], c[3], math.floor(255 * (a or 1) + 0.5)} end
local function key_name(code)
    code = tonumber(code) or 0
    if (code >= 65 and code <= 90) or (code >= 48 and code <= 57) then return string.char(code) end
    return '#' .. code
end
-- text with a drop shadow; sizes stay at 17 px and up (at 1080p) so the strokes stay solid
local function heavy(d, str, x, y, size, font, colour, align)
    local s = d.scale
    d:text(str, x + math.max(1, 2 * s), y + math.max(1, 2 * s), {size = size, font = font, colour = rgba(INK, 0.75), z = 4, align = align})
    d:text(str, x, y, {size = size, font = font, colour = colour, z = 5, align = align})
end

local RED, WARN_AT, WARN = {255, 48, 40}, 0.25, {t = 0}
local SOS_BEACON = 145   -- StratagemType of the SOS Beacon
local ORANGE, GREY = {255, 138, 36}, {120, 124, 128}
local ICON_RED = {216, 59, 51}   -- her skill icons' own red (the tile draws the icon's red in this colour)
local ICONS = {}
for i, id in ipairs({'mostima_s1', 'mostima_s2', 'mostima_s3'}) do
    local okI, handle = pcall(hd2.resources.image, id)
    if okI and handle then ICONS[i] = handle end   -- (no images yet: the tiles show short names)
end
-- kitbase:list.lua begin. Shared by the GFL2 kits' HUDs: written by tools/kitbase_sync.py from kitbase/hud/list.lua, so edit
-- it there (the kit names itself in KIT, above).
-------------------------------------------------------------------------- the stratagem list, to sit beside --
-- The list's entries and their icons' rectangles come from HD2Runtime's slot overlay (code / research from
-- HD2Runtime by SkyeShade, its internal modules); without them the abilities show at a fixed place under the list.
local L = {on = true, entries = nil, wait = 0, proven = false}
local okA, SO = pcall(require, 'hd2runtime/runtime/stratagem_slot_overlay')
local okB, W = pcall(require, 'hd2runtime/runtime/event_world')
local okC, SEL = pcall(require, 'hd2runtime/runtime/stratagem_selector')
if not (okA and okB and okC and type(SO) == 'table' and type(SO.hud_entries) == 'function' and type(SO.rect) == 'function'
        and type(W) == 'table' and type(W.open) == 'function' and type(SEL) == 'table' and type(SEL.prove) == 'function') then
    L.on = false
    log('[' .. X.kit .. ' HUD] the stratagem list cannot be followed on this HD2Runtime: abilities always shown')
end
local said = {}
local function why_not(what, why)
    local key = what .. ': ' .. tostring(why)
    if said[key] then return end
    said[key] = true
    log('[' .. X.kit .. ' HUD] list: ' .. key)
end
-- {left, top, right, size, step, alpha} of the open list (top-left origin), false when it is closed, nil when unknown
local function list_box(d, dt)
    if not L.on then return nil end
    local world = W.open()
    if not world then why_not('no world', 'not open') return nil end
    if not L.proven then
        local proven, why = SEL.prove(world)
        if not proven then why_not('not proven yet', why) return nil end
        L.proven = true
        log('[' .. X.kit .. ' HUD] the stratagem list can be followed on this build')
    end
    L.wait = L.wait - dt
    if not L.entries or L.wait <= 0 then
        L.wait = 0.5
        local entries, why = SO.hud_entries(world)
        L.entries = entries
        if not entries then why_not('no list', why) end
    end
    if not L.entries then L.full = nil return nil end
    local H = d.height or (d.width * 9 / 16)
    local box, tops, total = nil, {}, 0
    local seen, sos, sos_shown, reinforce = {}, false, false, nil
    for idx, e in pairs(L.entries) do
        if idx == 0 then reinforce = e end
        local kind = tonumber(e.type) or 0
        if kind == SOS_BEACON then sos = true end
        local used = kind ~= 0 and kind ~= 0xFFFFFFFF
        if used then total = total + 1 end
        local r = SO.rect(world, e.icon)
        seen[#seen + 1] = string.format('%s:%d%s', tostring(idx), kind, r and string.format('@%.0f', H - (r.y + r.h)) or '-')
        if r and kind == SOS_BEACON then sos_shown = true end
        if r then
            local top = H - (r.y + r.h)
            tops[#tops + 1] = top
            if not box then box = {left = r.x, top = top, bottom = top + r.h, size = r.h, alpha = r.alpha or 1}
            else
                box.left = math.min(box.left, r.x); box.top = math.min(box.top, top); box.bottom = math.max(box.bottom, top + r.h)
                box.alpha = math.max(box.alpha, r.alpha or 1)
            end
        end
    end
    table.sort(seen)
    local view = string.format('%d of %d used entries shown: %s', #tops, total, table.concat(seen, ' '))
    if view ~= L.last_view and (L.views or 0) < 40 then L.last_view = view; L.views = (L.views or 0) + 1; log('[' .. X.kit .. ' HUD] list: ' .. view) end
    -- open or closed, by how many icons show: the open list shows the whole loadout (7, more with event stratagems;
    -- limited-use ones stay listed), and its most this mission is learned the first time it opens; the closed list
    -- keeps only Reinforce and the few stratagems inbound or recharging. Open: the most, or one fewer (the SOS Beacon
    -- hidden while it recharges).
    if not box then return false end
    L.full = math.max(L.full or 0, #tops)
    if L.full < 4 or #tops < L.full - 1 then return false end
    table.sort(tops)
    local step
    for i = 2, #tops do
        local gap = tops[i] - tops[i - 1]
        if gap > box.size * 0.5 and (not step or gap < step) then step = gap end
    end
    step = step or box.size * 1.2
    box.step = step
    return box
end

-- kitbase:list.lua end
---------------------------------------------------------------------------------------------- the abilities --
local function ability(d, i, x, y, size, alpha)
    local s = d.scale
    local left, full = tonumber(state.cd[i - 1]), math.max(0.01, tonumber(state.cd_max[i - 1]))
    local ready = left <= 0.05
    local passive = false
    local on = (i == 1 and state.z_on ~= 0) or (i == 2 and state.x_on ~= 0) or (i == 3 and state.c_on ~= 0)
    local later = false
    local a = alpha
    -- the icon's tile, framed like a stratagem's
    local t = math.max(1, 2 * s)
    local frame = ready and rgba(ELECTRIC, a) or rgba(GREY, a * 0.8)
    d:rect(x, y, size, size, rgba(INK, a * 0.9), 1)
    d:rect(x, y, size, t, frame, 2); d:rect(x, y + size - t, size, t, frame, 2)
    d:rect(x, y, t, size, frame, 2); d:rect(x + size - t, y, t, size, frame, 2)
    if ICONS[i] then
        local pad = size * 0.08
        d:image(ICONS[i], x + pad, y + pad, size - 2 * pad, size - 2 * pad, {z = 3,
            colours = ready and {r = rgba(ICON_RED, 1), g = {255, 255, 255, 255}} or {r = rgba(GREY, 1), g = {150, 154, 158, 255}},
            colour = {255, 255, 255, math.floor(255 * a + 0.5)}})
    end
    if not ICONS[i] then
        heavy(d, SHORT[i], x + size / 2, y + size * 0.3, math.max(17 * s, size * 0.34), 'title', ready and rgba(TEXT, a) or rgba(MUTED, a), 'center')
    end
    if on then
        local txt = 'ON'
        heavy(d, txt, x + size / 2, y + size * 0.62, math.max(17 * s, size * 0.26), 'title', rgba(YELLOW, a), 'center')
    end
    if not ready then
        -- the part of the cooldown left, darkening the icon from the top
        d:rect(x + t, y + t, size - 2 * t, (size - 2 * t) * math.min(1, left / full), rgba(INK, a * 0.55), 4)
        heavy(d, string.format('%.0f', math.ceil(left)), x + size / 2, y + size * 0.25, math.max(20 * s, size * 0.42), 'title', rgba(TEXT, a), 'center')
    end
    -- the name, and the key where a stratagem shows its code
    local tx = x + size + 10 * s
    local nsize = math.max(17 * s, size * 0.36)
    heavy(d, NAMES[i], tx, y + size * 0.02, nsize, 'title', ready and rgba(TEXT, a) or rgba(MUTED, a))
    local label = later and 'SOON' or X.labels[i] or ffi.string(state.key_label[i - 1])
    if i == 2 then label = label .. ('  %.1fs'):format(tonumber(state.x_charge)) end
    local ksize = math.max(18 * s, size * 0.4)
    heavy(d, label, tx, y + size * 0.5, ksize, 'title', ready and rgba(YELLOW, a) or rgba(MUTED, a))
    if not ready and not passive then
        local kw = d:text_width(label, ksize, 'title') or (ksize * #label * 0.6)
        heavy(d, string.format('%.0fs', math.ceil(left)), tx + kw + 12 * s, y + size * 0.5, ksize, 'title', rgba(TEXT, a * 0.8))
    end
end

local function abilities(d, box, only)
    local s = d.scale
    local size, step, x, y, a
    if box then
        size, step, a = box.size, box.step, box.alpha
        x = box.left + 290 * s          -- past the list's names
        y = box.top
    else
        size, step, a = 44 * s, 52 * s, 1
        x, y = 330 * s, 90 * s
    end
    local shown = {}
    for i = 1, 3 do if not only or tonumber(state.cd[i - 1]) > 0.05 then shown[#shown + 1] = i end end
    if #shown == 0 then return end
    -- a panel like the list's
    local w = size + 10 * s + math.max(230 * s, size * 5)
    d:rect(x - 10 * s, y - 10 * s, w + 20 * s, step * #shown + 20 * s - (step - size), rgba(PANEL, a * 0.72), 0)
    d:rect(x - 10 * s, y - 10 * s, 3 * s, step * #shown + 20 * s - (step - size), rgba(ELECTRIC, a), 1)
    for k, i in ipairs(shown) do ability(d, i, x, y + (k - 1) * step, size, a) end
end

------------------------------------------------- her state: X's charge, the slowed, the held shots, bottom middle --
local function status_bar(d)
    local s = d.scale
    local H = d.height or (d.width * 9 / 16)
    local cx, y = d.width / 2, H - 64 * s
    local bits = {}
    local charge, cmax = tonumber(state.x_charge), math.max(0.1, tonumber(state.x_max))
    if state.x_on ~= 0 or charge < cmax - 0.05 then
        local bw, bh = 300 * s, 8 * s
        d:rect(cx - bw / 2, y + 20 * s, bw, bh, rgba(INK, 0.7), 1)
        d:rect(cx - bw / 2, y + 20 * s, bw * math.min(1, charge / cmax), bh, rgba(state.x_on ~= 0 and YELLOW or ELECTRIC, 0.9), 2)
        bits[#bits + 1] = (state.x_on ~= 0 and 'LOCK %.1fs' or 'CHARGING %.1fs'):format(charge)
    end
    if state.z_on ~= 0 then bits[#bits + 1] = ('ATK UP %.0fs'):format(math.ceil(tonumber(state.z_in))) end
    if state.c_on ~= 0 then bits[#bits + 1] = ('KEY OF CHRONOLOGY %.0fs'):format(math.ceil(tonumber(state.c_in))) end
    if tonumber(state.slowed) > 0 then bits[#bits + 1] = ('SLOWED %d'):format(tonumber(state.slowed)) end
    if tonumber(state.held) > 0 then bits[#bits + 1] = ('HELD SHOTS %d'):format(tonumber(state.held)) end
    if #bits > 0 then heavy(d, table.concat(bits, '   '), cx, y - 6 * s, 20 * s, 'title', rgba(YELLOW, 1), 'center') end
end

------------------------------------------------------------------------- settings in the Mod Options Menu --
-- Mostima's numbers as rows on the escape menu's MODS tab (Mod Options Menu by CowboyBingus, its public api 1), read
-- from and written to mostima.dll (mostima_option_get / mostima_option_set, the mostima.ini names). The menu keeps what
-- the player applies; until then a row starts from mostima.ini. Keys stay in mostima.ini.
local OPTIONS = {
    {'z_cooldown', 'slider', 'ATK Up: Cooldown', 0, 180, 1, 'Seconds from ATK Up until it can be used again.', true},
    {'z_mult', 'slider', 'ATK Up: Extra Damage', 0, 3, 0.05, 'Her hits deal this much more while it lasts (1: +100%).'},
    {'z_seconds', 'slider', 'ATK Up: Time', 1, 60, 1, 'Seconds it lasts.'},
    {'x_charge', 'slider', 'Lock of Shattered Time: Charge', 1, 20, 0.5, 'Seconds of charge at most (it drains while on, charges while off).', true},
    {'x_size', 'slider', 'Lock of Shattered Time: Size', 10, 50, 1, 'Metres across the square in front of her.'},
    {'x_dps', 'slider', 'Lock of Shattered Time: Damage', 0, 2000, 50, 'Damage a second on the enemies in it.'},
    {'x_slow', 'slider', 'Lock of Shattered Time: Slow', 0, 0.99, 0.01, 'How much the enemies in it are slowed (0.98: to 2% speed, near a stop).'},
    {'x_effect', 'slider', 'Lock of Shattered Time: Look', 0, 4, 1, 'How the square shows as it opens (no damage, no push): 0 nothing, 1 rocket pod impacts, 2 artillery shells, 3 380mm shells, 4 Hellpod landings.'},
    {'x_hold_shots', 'toggle', 'Lock of Shattered Time: Hold Shots', nil, nil, nil, 'Shots in the square are held and fly on when it closes.'},
    {'c_cooldown', 'slider', 'Key of Chronology: Cooldown', 0, 300, 1, 'Seconds from Key of Chronology until it can be used again.', true},
    {'c_seconds', 'slider', 'Key of Chronology: Time', 1, 60, 1, 'Seconds of waves.'},
    {'c_every', 'slider', 'Key of Chronology: Wave Every', 0.5, 5, 0.1, 'Seconds between waves.'},
    {'c_reach', 'slider', 'Key of Chronology: Reach', 10, 60, 1, 'Metres the fan reaches.'},
    {'c_slow', 'slider', 'Key of Chronology: Slow', 0, 0.95, 0.05, 'How much a wave slows an enemy it reaches (0.7: to 30% speed).'},
    {'c_slow_for', 'slider', 'Key of Chronology: Slow Time', 0, 10, 0.25, 'Seconds a wave\'s slow lasts.'},
    {'p_radius', 'slider', 'Time Dilation: Radius', 0, 40, 1, 'Metres around her where enemies are slowed.', true},
    {'p_slow', 'slider', 'Time Dilation: Slow', 0, 0.5, 0.05, 'How much enemies near her are slowed (0.15: 15%).'},
    {'aura', 'slider', 'Skill Aura: Faster Cooldowns', 0, 2, 0.05, 'Her cooldowns run this much faster (0.5: 50%).'},
}

pcall(ffi.cdef, [[
typedef int (*mostopt_get)(const char *name, double *out);
typedef int (*mostopt_set)(const char *name, double value);
typedef int (*mostopt_screen)(unsigned version);
]])
local O = {done = false, wait = 0}
local function options_step(dt)
    if O.done then return end
    O.wait = O.wait - dt
    if O.wait > 0 then return end
    O.wait = 2
    local menu = rawget(_G, 'ModOptionsMenu')
    if not menu or menu.api ~= 1 then return end
    local module = k32.mosthud1_GetModuleHandleA('mostima.dll')
    if module == nil then return end
    -- with the character kits' options screen there (HellForge's screens over the game) her rows stay off this menu
    local op = k32.mosthud1_GetProcAddress(module, 'mostima_options_screen')
    if op ~= nil and ffi.cast('mostopt_screen', op)(1) == 1 then
        O.done = true
        log('[Mostima HUD] options: on the character kits\' options screen (F9), not on the Mod Options Menu')
        return
    end
    local gp, sp = k32.mosthud1_GetProcAddress(module, 'mostima_option_get'), k32.mosthud1_GetProcAddress(module, 'mostima_option_set')
    if gp == nil or sp == nil then O.done = true; log('[Mostima HUD] options: this mostima.dll has no options (update Mostima)') return end
    O.done = true
    local get, set = ffi.cast('mostopt_get', gp), ffi.cast('mostopt_set', sp)
    local out = ffi.new('double[1]')
    local count = 0
    for _, o in ipairs(OPTIONS) do
        local key, kind = o[1], o[2]
        if get(key, out) == 1 then
            local current = tonumber(out[0])
            local id = 'yui.mostima.' .. key
            local spec = {type = kind, label = o[3], mod = 'Mostima', mod_id = 'yui.mostima', description = o[7], gap = o[8] or nil}
            if kind == 'toggle' then spec.default = current ~= 0
            elseif kind == 'choice' then spec.type, spec.min, spec.max, spec.step, spec.default = 'slider', 0, #o[4] - 1, 1, current
            else
                spec.min, spec.max, spec.step = o[4], o[5], o[6]
                spec.default = math.max(o[4], math.min(o[5], current))
            end
            local ok, why = menu.register_option(id, spec)
            if ok then
                count = count + 1
                local function push(value)
                    if type(value) == 'boolean' then value = value and 1 or 0 end
                    if type(value) == 'number' then set(key, value) end
                end
                local saved = menu.get(id)
                if saved ~= nil then push(saved) end
                menu.on_change(id, function(value) push(value) end)
            else
                log('[Mostima HUD] options: ' .. key .. ' not added: ' .. tostring(why))
            end
        end
    end
    log(('[Mostima HUD] options: %d settings on the MODS tab'):format(count))
end

-------------------------------------------------- 0.1.9: her Helldiver's animation events, for the wand's wave --
-- Which of these names her Helldiver's animation state machine takes (Unit.has_animation_event, as Jump Probe read
-- them): logged once in a mission, to pick one that looks like waving the wand for her cast. Nothing is played.
local WAVE_EVENTS = {
    'melee', 'melee_start', 'melee_attack', 'melee_light', 'melee_heavy', 'melee_swing', 'melee_bash', 'melee_stab',
    'melee_slash', 'melee_quick', 'melee_generic', 'swing', 'attack', 'attack_melee', 'bash', 'stab', 'slash', 'punch',
    'shove', 'push', 'strike', 'throw', 'throw_start', 'throw_grenade', 'grenade_throw', 'grenade', 'throw_stratagem',
    'stratagem_throw', 'stratagem', 'call_in', 'emote', 'emote_wave', 'wave', 'wave_hand', 'salute', 'point', 'ping',
    'gesture', 'cheer', 'high_five', 'hug', 'stim', 'inject', 'interact', 'use', 'pickup', 'pick_up', 'cast', 'recoil',
    'fire', 'fire_single', 'shoot', 'equip', 'unequip', 'holster', 'draw', 'inspect', 'reload', 'reload_fast', 'melee_shield',
}
local WV = {done = false, wait = 3}
local function wave_scan(dt)
    if WV.done then return end
    WV.wait = WV.wait - dt
    if WV.wait > 0 then return end
    WV.wait = 5
    local S = rawget(_G, 'stingray')
    if type(S) ~= 'table' or not S.Application or not S.World or not S.Unit then return end
    local units = {}
    for _, world in ipairs(S.Application.worlds() or {}) do
        local ok, list = pcall(S.World.units_by_resource, world, 'content/fac_helldivers/cha_avatar/avatar_helldiver')
        if ok and type(list) == 'table' then for _, u in ipairs(list) do units[#units + 1] = u end end
    end
    if #units == 0 then return end
    local found = {}
    for _, name in ipairs(WAVE_EVENTS) do
        local ok, has = pcall(S.Unit.has_animation_event, units[1], name)
        if ok and has then found[#found + 1] = name end
    end
    WV.done = true
    WV.found = found
    log('[Mostima HUD] her Helldiver\'s animation events (of ' .. #WAVE_EVENTS .. ' names tried): ' .. (#found > 0 and table.concat(found, ', ') or 'none'))
end

-- 0.2.0 (a test): as she casts with her wand, something plays on her (the DLL's wand_test): 1 the first event of a
-- melee-like list her state machine has, 2 the Stim Pistol's one-handed fire clip played directly
local CAST_PREFER = {'melee_swing', 'melee_attack', 'melee_light', 'melee', 'swing', 'attack', 'slash', 'bash', 'throw', 'throw_start', 'grenade_throw', 'wave', 'point'}
local CAST_CLIP = 'content/fac_helldivers/cha_avatar/animation/weapons/stim_pistol/stim_pistol_fire_onehand'
local CT = {last = nil, told = 0}
local function cast_step()
    local casts = tonumber(state.wand_casts)
    if CT.last == nil then CT.last = casts return end
    if casts == CT.last then return end
    CT.last = casts
    local mode = tonumber(state.wand_test)
    if mode == 0 then return end
    local S = rawget(_G, 'stingray')
    if type(S) ~= 'table' or not S.Application then return end
    local unit
    for _, world in ipairs(S.Application.worlds() or {}) do
        local ok, list = pcall(S.World.units_by_resource, world, 'content/fac_helldivers/cha_avatar/avatar_helldiver')
        if ok and type(list) == 'table' and list[1] then unit = list[1] break end
    end
    if not unit then return end
    if mode == 1 then
        local name
        local have = {}
        for _, n in ipairs(WV.found or {}) do have[n] = true end
        for _, n in ipairs(CAST_PREFER) do if have[n] then name = n break end end
        if not name then if CT.told < 3 then CT.told = CT.told + 1; log('[Mostima HUD] cast: no melee-like event found to play') end return end
        local ok, err = pcall(S.Unit.animation_event, unit, name)
        if CT.told < 10 then CT.told = CT.told + 1; log('[Mostima HUD] cast: event ' .. name .. (ok and ' played' or (' failed: ' .. tostring(err)))) end
    elseif mode == 2 then
        local ok, err = pcall(S.Unit.crossfade_animation, unit, CAST_CLIP, 1, 0.1, false)
        if CT.told < 10 then CT.told = CT.told + 1; log('[Mostima HUD] cast: the Stim Pistol\'s one-handed fire clip ' .. (ok and 'started' or ('failed: ' .. tostring(err)))) end
    end
end

-------------------------------------------------- 0.2.2: does her wand's own animation play? ---------------------
-- Her wand is the unit yui/mostima/wand (our model, our bones swing and ring, our state machine: idle, fire on the
-- event "fire"). Logged once a mission: how many wand units there are and what the first one has (a state machine, the
-- events fire and fire_done, the joints). On each cast: the swing joint's local rotation sampled for 0.6 s, the most it
-- turned logged. After 3 casts that turned nothing, the HUD sends "fire" to the wand itself on the next casts: if the
-- swing turns then, the game never sends the wand its "fire"; if not, the state machine or the clip does nothing.
local WC = {logged = false, last = nil, sample = nil, still = 0, sent = 0, lines = 0}
local function wc_log(text) if WC.lines < 40 then WC.lines = WC.lines + 1; log('[Mostima HUD] wand check: ' .. text) end end
local function wand_unit(S)
    local all = {}
    for _, world in ipairs(S.Application.worlds() or {}) do
        local ok, list = pcall(S.World.units_by_resource, world, 'yui/mostima/wand')
        if ok and type(list) == 'table' then for _, u in ipairs(list) do all[#all + 1] = u end end
    end
    return all[1], #all
end
local function call(f, ...) if type(f) ~= 'function' then return 'n/a' end local ok, r = pcall(f, ...) if not ok then return 'error' end return tostring(r) end
local function swing_rot(S, u)
    local okN, node = pcall(S.Unit.node, u, 'swing')
    if not okN or node == nil then return nil end
    local okR, q = pcall(S.Unit.local_rotation, u, node)
    if not okR or q == nil then return nil end
    local okE, x, y, z, w = pcall(S.Quaternion.to_elements, q)
    if not okE then return nil end
    return {x, y, z, w}
end
-- 0.2.3 (0.2.2 played: the swing joint turns 27-60 degrees each cast, yet the wand does not wave): where the meshes'
-- joints hang (each one's scene graph parent) and how far the body joint and the tip move in the world each cast, against
-- the swing: if body moves and the picture does not, the mesh is not drawn on its joint
local function node_of(S, u, name) local ok, i = pcall(S.Unit.node, u, name) if ok then return i end return nil end
local function wpos(S, u, name)
    local i = node_of(S, u, name)
    if i == nil then return nil end
    local ok, v = pcall(S.Unit.world_position, u, i)
    if not ok or v == nil then return nil end
    local okE, x, y, z = pcall(S.Vector3.to_elements, v)
    if not okE then return nil end
    return {x, y, z}
end
local function dist(a, b) if not a or not b then return 0 end return math.sqrt((a[1] - b[1]) ^ 2 + (a[2] - b[2]) ^ 2 + (a[3] - b[3]) ^ 2) end
local function parents(S, u)
    local idx = {}
    for _, j in ipairs({'swing', 'ring', 'body', 'ring_mesh', 'attach_muzzle', 'IK_right'}) do idx[j] = node_of(S, u, j) end
    local name_of = {}
    for j, i in pairs(idx) do if i ~= nil then name_of[i] = j end end
    local out = {}
    for _, j in ipairs({'body', 'ring_mesh', 'ring', 'attach_muzzle', 'swing'}) do
        local i = idx[j]
        local p = 'n/a'
        if i ~= nil and S.Unit.scene_graph_parent then
            local ok, pi = pcall(S.Unit.scene_graph_parent, u, i)
            if ok then p = pi == nil and 'none' or (name_of[pi] or ('#' .. tostring(pi))) end
        end
        out[#out + 1] = ('%s(#%s) under %s'):format(j, tostring(i), p)
    end
    local okN, n = pcall(S.Unit.num_scene_graph_items, u)
    return table.concat(out, ', ') .. '; ' .. tostring(okN and n or '?') .. ' scene graph items'
end
local function wand_check(dt)
    local S = rawget(_G, 'stingray')
    if type(S) ~= 'table' or not S.Application or not S.World or not S.Unit then return end
    local u, n = wand_unit(S)
    if not WC.logged and u then
        WC.logged = true
        local U = S.Unit
        local has = {}
        for _, j in ipairs({'swing', 'ring', 'body', 'ring_mesh', 'attach_muzzle'}) do has[#has + 1] = j .. ' ' .. call(U.has_node, u, j) end
        wc_log(('%d wand unit(s); the first: state machine %s, blender %s, event fire %s, fire_done %s; joints: %s; swing now %s'):format(n,
            call(U.has_animation_state_machine, u), call(U.has_animation_blender, u), call(U.has_animation_event, u, 'fire'),
            call(U.has_animation_event, u, 'fire_done'), table.concat(has, ', '), (function() local r = swing_rot(S, u) return r and ('%.3f %.3f %.3f %.3f'):format(r[1], r[2], r[3], r[4]) or 'unreadable' end)()))
        local okP, pl = pcall(parents, S, u)
        wc_log('joints: ' .. (okP and pl or ('unreadable: ' .. tostring(pl))))
    end
    local casts = tonumber(state.wand_casts)
    if WC.last == nil then WC.last = casts end
    if casts ~= WC.last then
        WC.last = casts
        if u and not WC.sample then
            local base = swing_rot(S, u)
            local sent = false
            if WC.still >= 3 and WC.sent < 5 then
                WC.sent = WC.sent + 1
                local ok = pcall(S.Unit.animation_event, u, 'fire')
                sent = ok and 'sent' or 'send failed'
            end
            WC.sample = {u = u, base = base, t = 0, most = 0, sent = sent, hand0 = wpos(S, u, 'IK_right'), body0 = wpos(S, u, 'body'), tip0 = wpos(S, u, 'attach_muzzle'), bodyMost = 0, tipMost = 0}
        elseif not u then wc_log('a cast, but no wand unit found') end
    end
    local sm = WC.sample
    if sm then
        sm.t = sm.t + dt
        local r = sm.base and swing_rot(S, sm.u)
        if r then
            local d = math.abs(r[1] * sm.base[1] + r[2] * sm.base[2] + r[3] * sm.base[3] + r[4] * sm.base[4])
            local deg = 2 * math.deg(math.acos(math.min(1, d)))
            if deg > sm.most then sm.most = deg end
        end
        -- against her hand (IK_right stays still in the wand: it hangs off the root), so her own moving does not count
        local h, b, t = wpos(S, sm.u, 'IK_right'), wpos(S, sm.u, 'body'), wpos(S, sm.u, 'attach_muzzle')
        if h and sm.hand0 and b and sm.body0 and t and sm.tip0 then
            local function rel(p, q) return {p[1] - q[1], p[2] - q[2], p[3] - q[3]} end
            local db, dtip = dist(rel(b, h), rel(sm.body0, sm.hand0)), dist(rel(t, h), rel(sm.tip0, sm.hand0))
            if db > sm.bodyMost then sm.bodyMost = db end
            if dtip > sm.tipMost then sm.tipMost = dtip end
        end
        if sm.t >= 0.6 then
            wc_log(('cast: the swing turned at most %.1f degrees in 0.6 s; against the hand the body joint moved %.3f m, the tip %.3f m%s%s'):format(sm.most, sm.bodyMost, sm.tipMost, sm.base and '' or ' (its rotation unreadable)',
                sm.sent and (', the HUD itself ' .. sm.sent .. ' "fire" to the wand') or ', the game alone'))
            if sm.most < 1 and not sm.sent then WC.still = WC.still + 1 end
            WC.sample = nil
        end
    end
end

local overlay = hd2.ui.overlay({id = 'kit', owner = OWNER})
overlay:draw(function(d, dt)
    dt = tonumber(dt) or 0
    gfl2_step(dt)
    if not O.failed then
        local okO, errO = pcall(options_step, dt)
        if not okO then O.failed = true; log('[Mostima HUD] options failed: ' .. tostring(errO)) end
    end
    if not find(dt) then return end
    if state.in_mission == 0 then return end
    if not WC.failed then
        local okK, errK = pcall(wand_check, dt)
        if not okK then WC.failed = true; log('[Mostima HUD] wand check failed, off: ' .. tostring(errK)) end
    end
    local okW, errW = pcall(wave_scan, dt)
    if not okW then WV.done = true; log('[Mostima HUD] the event scan failed: ' .. tostring(errW)) end
    if not CT.failed then
        local okC, errC = pcall(cast_step)
        if not okC then CT.failed = true; log('[Mostima HUD] the cast animation failed, off: ' .. tostring(errC)) end
    end
    status_bar(d)
    local okL, box = pcall(list_box, d, dt)
    if not okL then L.on = false; log('[Mostima HUD] following the list failed, abilities always shown: ' .. tostring(box)); box = nil end
    if box == false then                 -- the list is closed: the skills on cooldown only, under where the open list ends
        if X.always then                 -- (beside the closed list they covered Reinforce and the stratagems recharging)
            local s = d.scale
            local H = d.height or (d.width * 9 / 16)
            local lb = X.last_box
            local size = lb and lb.size or 44 * s
            local step = lb and lb.step or 52 * s
            local left = math.max(20 * s, lb and lb.left or 40 * s)
            local top = lb and (lb.bottom + step * 0.6) or H * 0.45
            abilities(d, {alpha = 1, size = size, step = step, left = left - 290 * s, top = top}, true)
        end
        return
    end
    -- remembered only while the list is fully shown and on screen (it slides off to the left as it closes)
    if box and (box.alpha or 1) >= 0.95 and box.left >= 0 and (not X.last_box or box.left >= X.last_box.left - 2) then
        X.last_box = {left = box.left, top = box.top, bottom = box.bottom, size = box.size, step = box.step}
    end
    abilities(d, box or nil)
end)

log('[Mostima HUD] ready (waiting for Mostima)')
