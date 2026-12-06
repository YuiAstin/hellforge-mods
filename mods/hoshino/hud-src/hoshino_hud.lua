-- Hoshino HUD (mods/yui/hoshino_hud): Hoshino's skills beside the mission's stratagem list (shown with it, as the
-- kits' HUDs do) and her state at the bottom middle (her mode, the barrier's hits and time, her high-explosive rounds),
-- drawn with HD2Runtime's screen overlay (hd2.ui.overlay). Hoshino is a HellForge code mod; this reads its state through
-- LuaJIT's ffi (hoshino.dll exports hoshino_hud_state, layout version 1). Built from the Mostima HUD.
local OWNER = 'mods/yui/hoshino_hud'

local sink, sink_tried
local function log(message)
    pcall(print, message)
    if not sink_tried then
        sink_tried = true
        local ok, result = pcall(function() return CowboyBingusModLoader.open_log('HoshinoHUD.log') end)
        if ok then sink = result end
    end
    if sink then
        if not pcall(function() sink:write(message .. '\n'); if sink.flush then sink:flush() end end) then sink = nil end
    end
end

local ok, hd2 = pcall(require, 'mods/skyeshade/hd2runtime')
if not ok or type(hd2) ~= 'table' or type(hd2.ui) ~= 'table' or type(hd2.ui.overlay) ~= 'function' then
    log('[Hoshino HUD] HD2Runtime with hd2.ui.overlay is not available: no HUD (' .. tostring(hd2) .. ')')
    return
end

local ffi = require('ffi')
pcall(ffi.cdef, [[
typedef struct hoshhud1_state { uint32_t version, in_mission; float cd[3], cd_max[3]; uint32_t z_on, x_on, c_on, defense; float z_shield, z_shield_max, x_in; uint32_t x_hits, x_hits_max, z_rounds; uint32_t keys[3]; char key_label[3][24]; uint32_t charges, plate_hits; } hoshhud1_state;
void *hoshhud1_GetModuleHandleA(const char *name) __asm__("GetModuleHandleA");
void *hoshhud1_GetProcAddress(void *module, const char *name) __asm__("GetProcAddress");
]])
local k32 = ffi.load('kernel32')

local ELECTRIC, YELLOW, INK, PANEL, TEXT, MUTED = {244, 127, 176}, {255, 214, 90}, {8, 9, 10}, {12, 14, 16}, {240, 243, 245}, {150, 156, 160}
local NAMES = {'TACTICAL SUPPRESSION', 'STRENGTHENED DEFENSIVE STANCE', 'CONCENTRATED BREAKTHROUGH'}
-- Her text in the game's language: Simplified (cn) or Traditional (tc) Chinese, else English. A line the game's fonts
-- cannot draw yet stays English. Skill names are Blue Archive's own: Hoshino's EX for S1, Hoshino (Armed) for S2 and S3
-- (the Taiwan server's in Traditional where known). The language also goes to hoshino.dll, for her options screen.
local ZH = {
    cn = {['TACTICAL SUPPRESSION'] = '战术镇压', ['STRENGTHENED DEFENSIVE STANCE'] = '防御姿势强化',
        ['CONCENTRATED BREAKTHROUGH'] = '集中突破', ON = '启动', SOON = '即将开放', GUARD = '防御型', ASSAULT = '攻击型',
        BARRIER = '屏障 %d 次  %.0f秒', HE = '高爆弹 %d', SHIELD = '护盾 %.0f', PLATE = '护具 %d', GRENADES = '手雷 %d', SECONDS = '%.0f秒'},
    tc = {['TACTICAL SUPPRESSION'] = '戰術鎮壓', ['STRENGTHENED DEFENSIVE STANCE'] = '強化防禦姿勢',
        ['CONCENTRATED BREAKTHROUGH'] = '集中突破', ON = '啟動', SOON = '即將開放', GUARD = '防禦型', ASSAULT = '攻擊型',
        BARRIER = '屏障 %d 次  %.0f秒', HE = '高爆彈 %d', SHIELD = '護盾 %.0f', PLATE = '防彈衣 %d', GRENADES = '手榴彈 %d', SECONDS = '%.0f秒'},
}
local EN = {ON = 'ON', SOON = 'SOON', GUARD = 'GUARD', ASSAULT = 'ASSAULT', BARRIER = 'BARRIER %d HITS  %.0fs', HE = 'HE ROUNDS %d',
    SHIELD = 'SHIELD %.0f', PLATE = 'PLATE %d', GRENADES = 'GRENADES %d', SECONDS = '%.0fs'}
local LANG = {code = nil, at = -1, fn = nil}
pcall(ffi.cdef, [[typedef void (*hoshlang1)(unsigned int version, const char *code);]])
-- tells hoshino.dll the game's language (once a second; the DLL may load after the HUD)
local function lang_tell(code)
    if not LANG.fn then
        local module = k32.hoshhud1_GetModuleHandleA('hoshino.dll')
        local proc = module ~= nil and k32.hoshhud1_GetProcAddress(module, 'hoshino_language') or nil
        if proc == nil then return end
        LANG.fn = ffi.cast('hoshlang1', proc)
    end
    LANG.fn(1, code or '')
end
local function lang_table()
    local now = os.clock()
    if now - LANG.at >= 1 or now < LANG.at then
        LANG.at = now
        local ok, code = pcall(function() return hd2.text and hd2.text.language and hd2.text.language() end)
        LANG.code = ok and type(code) == 'string' and code or nil
        lang_tell(LANG.code)
    end
    return ZH[LANG.code]
end
-- the text for `key` (an English line, or a name in EN) in the game's language, when it can be drawn
local function tr(d, key)
    local zh = lang_table()
    local t = zh and zh[key]
    if t and (not d.can_draw or d:can_draw(t, 'title')) then return t end
    return EN[key] or key
end

-- the kit, for the shared parts below
local KIT = {name = 'Hoshino', id = 'hoshino', module = k32.hoshhud1_GetModuleHandleA, proc = k32.hoshhud1_GetProcAddress}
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
    local module = k32.hoshhud1_GetModuleHandleA('hoshino.dll')
    if module == nil then return nil end
    local proc = k32.hoshhud1_GetProcAddress(module, 'hoshino_hud_state')
    if proc == nil then return nil end
    local fn = ffi.cast('hoshhud1_state *(*)(void)', proc)
    local s = fn()
    if s == nil or s.version < 1 then return nil end
    refresh = function() fn() end
    state = s
    log('[Hoshino HUD] connected to Hoshino')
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
local ICON_RED = {216, 59, 51}   -- her skill icons' red (the tile draws the icon's red in this colour)
local ICONS = {}
for i, id in ipairs({'hoshino_s1', 'hoshino_s2', 'hoshino_s3'}) do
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
    local on = (i == 1 and state.z_on ~= 0) or (i == 2 and state.x_on ~= 0) or (i == 3 and state.c_on ~= 0)
    local later = false
    local a = alpha
    -- the icon's tile, framed like a stratagem's
    local t = math.max(1, 2 * s)
    local frame = (ready and not later) and rgba(ELECTRIC, a) or rgba(GREY, a * 0.8)
    d:rect(x, y, size, size, rgba(INK, a * 0.9), 1)
    d:rect(x, y, size, t, frame, 2); d:rect(x, y + size - t, size, t, frame, 2)
    d:rect(x, y, t, size, frame, 2); d:rect(x + size - t, y, t, size, frame, 2)
    if ICONS[i] then
        local pad = size * 0.08
        local lit = ready and not later
        d:image(ICONS[i], x + pad, y + pad, size - 2 * pad, size - 2 * pad, {z = 3,
            colours = lit and {r = rgba(ICON_RED, 1), g = {255, 255, 255, 255}} or {r = rgba(GREY, 1), g = {150, 154, 158, 255}},
            colour = {255, 255, 255, math.floor(255 * a + 0.5)}})
    else
        heavy(d, SHORT[i], x + size / 2, y + size * 0.3, math.max(17 * s, size * 0.34), 'title', ready and rgba(TEXT, a) or rgba(MUTED, a), 'center')
    end
    if on then
        heavy(d, tr(d, 'ON'), x + size / 2, y + size * 0.62, math.max(17 * s, size * 0.26), 'title', rgba(YELLOW, a), 'center')
    end
    if not ready then
        -- the part of the cooldown left, darkening the icon from the top
        d:rect(x + t, y + t, size - 2 * t, (size - 2 * t) * math.min(1, left / full), rgba(INK, a * 0.55), 4)
        heavy(d, string.format('%.0f', math.ceil(left)), x + size / 2, y + size * 0.25, math.max(20 * s, size * 0.42), 'title', rgba(TEXT, a), 'center')
    end
    -- the name, and the key where a stratagem shows its code
    local tx = x + size + 10 * s
    local nsize = math.max(17 * s, size * 0.36)
    heavy(d, tr(d, NAMES[i]), tx, y + size * 0.02, nsize, 'title', (ready and not later) and rgba(TEXT, a) or rgba(MUTED, a))
    local label = later and tr(d, 'SOON') or X.labels[i] or ffi.string(state.key_label[i - 1])
    local ksize = math.max(18 * s, size * 0.4)
    heavy(d, label, tx, y + size * 0.5, ksize, 'title', (ready and not later) and rgba(YELLOW, a) or rgba(MUTED, a))
    if not ready then
        local kw = d:text_width(label, ksize, 'title') or (ksize * #label * 0.6)
        heavy(d, string.format(tr(d, 'SECONDS'), math.ceil(left)), tx + kw + 12 * s, y + size * 0.5, ksize, 'title', rgba(TEXT, a * 0.8))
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

------------------------------------- her state: her mode, the barrier, the high-explosive rounds, bottom middle --
local function status_bar(d)
    local s = d.scale
    local H = d.height or (d.width * 9 / 16)
    local cx, y = d.width / 2, H - 64 * s
    local bits = {}
    bits[#bits + 1] = tr(d, state.defense ~= 0 and 'GUARD' or 'ASSAULT')
    if state.x_on ~= 0 then
        local left, most = tonumber(state.x_hits), math.max(1, tonumber(state.x_hits_max))
        local bw, bh = 300 * s, 8 * s
        d:rect(cx - bw / 2, y + 20 * s, bw, bh, rgba(INK, 0.7), 1)
        d:rect(cx - bw / 2, y + 20 * s, bw * math.min(1, left / most), bh, rgba(ELECTRIC, 0.9), 2)
        bits[#bits + 1] = tr(d, 'BARRIER'):format(left, math.ceil(tonumber(state.x_in)))
    end
    if state.z_on ~= 0 then bits[#bits + 1] = tr(d, 'HE'):format(tonumber(state.z_rounds)) end
    if tonumber(state.z_shield) > 0 then bits[#bits + 1] = tr(d, 'SHIELD'):format(tonumber(state.z_shield)) end
    if tonumber(state.plate_hits) > 0 then bits[#bits + 1] = tr(d, 'PLATE'):format(tonumber(state.plate_hits)) end
    if tonumber(state.charges) > 0 then bits[#bits + 1] = tr(d, 'GRENADES'):format(tonumber(state.charges)) end
    heavy(d, table.concat(bits, '   '), cx, y - 6 * s, 20 * s, 'title', rgba(YELLOW, 1), 'center')
end

------------------------------------------------------------------------- settings in the Mod Options Menu --
-- Hoshino's numbers as rows on the escape menu's MODS tab (Mod Options Menu by CowboyBingus, its public api 1), read
-- from and written to hoshino.dll (hoshino_option_get / hoshino_option_set, the hoshino.ini names). The menu keeps what
-- the player applies; until then a row starts from hoshino.ini. Keys stay in hoshino.ini.
local OPTIONS = {
    {'z_cooldown', 'slider', 'Tactical Suppression: Cooldown', 0, 180, 1, 'Seconds from Tactical Suppression until it can be used again.', true},
    {'z_damage', 'slider', 'Tactical Suppression: Blast Damage', 0, 1000, 10, 'Damage of each round\'s blast.'},
    {'z_ap', 'slider', 'Tactical Suppression: Armour Penetration', 0, 10, 1, 'Armour her rounds and their blasts pierce (5: anti-tank).'},
    {'z_shield', 'slider', 'Tactical Suppression: Shield', 0, 1000, 10, 'Damage her shield takes before it breaks.'},
    {'z_shield_seconds', 'slider', 'Tactical Suppression: Shield Time', 1, 120, 1, 'Seconds her shield lasts at most.'},
    {'x_cooldown', 'slider', 'Defensive Stance: Cooldown', 0, 180, 1, 'Seconds from the barrier until it can be raised again.', true},
    {'bubble_hits', 'slider', 'Defensive Stance: Hits', 1, 100, 1, 'Hits the barrier takes before it breaks.'},
    {'bubble_seconds', 'slider', 'Defensive Stance: Time', 1, 60, 1, 'Seconds the barrier lasts at most.'},
    {'c_cooldown', 'slider', 'Concentrated Breakthrough: Cooldown', 0, 180, 1, 'Seconds from the grenades until they can be fired again.', true},
    {'c_damage', 'slider', 'Concentrated Breakthrough: Damage', 0, 2000, 10, 'Damage of each grenade\'s blast.'},
    {'c_fuse', 'slider', 'Concentrated Breakthrough: Fuse', 1, 120, 1, 'Seconds a grenade waits before it goes off by itself.'},
    {'plate_cut', 'slider', 'Guard: Plate', 0, 0.9, 0.01, 'How much less damage she takes with a plate on (0.24: 24%).', true},
    {'close_combat', 'slider', 'Guard: Close-Ranged Combat', 0, 1, 0.01, 'More damage dealt and less taken while the shield is up (0.16: 16%).'},
    {'tactics_more', 'slider', 'Guard: Effective Tactics', 0, 1, 0.01, 'More damage from her on a marked enemy (0.19: 19%).'},
    {'rapid_fire_damage', 'slider', 'Assault: Handgun Rapid Fire', 0, 2000, 10, 'Damage of the blast on her last target when her magazine runs empty.', true},
    {'vision_more', 'slider', 'Assault: Tactical Vision', 0, 1, 0.01, 'More damage on hits beyond its range (0.21: 21%).'},
    {'suppress_more', 'slider', 'Assault: Suppression', 0, 1, 0.01, 'More damage on her hits (0.14: 14%).'},
    {'fp_shield', 'choice', 'Iron Horus in First Person', {'Always Shown', 'Window Hidden While Aiming', 'Hidden'}, nil, nil, 'What shows of the Iron Horus while her camera is in first person.', true},
    {'shield_tilt', 'toggle', 'Iron Horus: Slant While Aiming', nil, nil, nil, 'While she aims, the Iron Horus held on the slant, as in her art. Its look only.'},
    {'shield_tilt_degrees', 'slider', 'Iron Horus: Slant (degrees)', -180, 180, 1, 'How far it slants, top towards her right (negative: her left). 55 is her art\'s.'},
    {'shield_tilt_fp', 'toggle', 'Iron Horus: Slant in First Person', nil, nil, nil, 'Slant it in first person too (its window then sits off her sights).'},
    {'stow_drop', 'slider', 'Iron Horus: Lower When Stowed', -0.5, 0.5, 0.01, 'Metres the Iron Horus sits lower on her back when stowed (0: the SH-20\'s place).'},
    {'one_handed', 'toggle', 'Every Weapon One-Handed', nil, nil, nil, 'Every weapon held in one hand, so the shield comes up with any of them (from the next mission).', true},
    {'pistol_underbarrel', 'choice', 'Her Pistol: Underbarrel', {'None', 'Laser Sight', 'Grenade Launcher', 'Shotgun', 'Flamethrower'}, nil, nil, 'Under her pistol\'s barrel, from the next pistol Concentrated Breakthrough gives her.', true},
    {'pistol_drum', 'choice', 'Her Pistol: Magazine', {'Standard', 'Drum (the Liberator\'s)'}, nil, nil, 'Her pistol\'s magazine, from the next pistol Concentrated Breakthrough gives her.'},
    {'pistol_sight', 'choice', 'Her Pistol: Sight', {'Iron Sights', 'Pistol Reflex Sight', 'Reflex Sight', 'Holographic Sight', '2x Tube Red Dot'}, nil, nil, 'Her pistol\'s sight, from the next pistol Concentrated Breakthrough gives her.'},
    {'pistol_silencer', 'toggle', 'Her Pistol: Silencer', nil, nil, nil, 'A silencer on her pistol, from the next pistol Concentrated Breakthrough gives her.'},
    {'pistol_rpm', 'slider', 'Her Pistol: Fire Rate', 0, 3000, 50, 'Rounds a minute, as fast as she can pull the trigger (0: the P-2\'s own).'},
}

pcall(ffi.cdef, [[
typedef int (*hoshopt_get)(const char *name, double *out);
typedef int (*hoshopt_set)(const char *name, double value);
typedef int (*hoshopt_screen)(unsigned version);
]])
local O = {done = false, wait = 0}
local function options_step(dt)
    if O.done then return end
    O.wait = O.wait - dt
    if O.wait > 0 then return end
    O.wait = 2
    local menu = rawget(_G, 'ModOptionsMenu')
    if not menu or menu.api ~= 1 then return end
    local module = k32.hoshhud1_GetModuleHandleA('hoshino.dll')
    if module == nil then return end
    -- with the character kits' options screen there (HellForge's screens over the game) her rows stay off this menu
    local op = k32.hoshhud1_GetProcAddress(module, 'hoshino_options_screen')
    if op ~= nil and ffi.cast('hoshopt_screen', op)(1) == 1 then
        O.done = true
        log('[Hoshino HUD] options: on the character kits\' options screen (F9), not on the Mod Options Menu')
        return
    end
    local gp, sp = k32.hoshhud1_GetProcAddress(module, 'hoshino_option_get'), k32.hoshhud1_GetProcAddress(module, 'hoshino_option_set')
    if gp == nil or sp == nil then O.done = true; log('[Hoshino HUD] options: this hoshino.dll has no options (update Hoshino)') return end
    O.done = true
    local get, set = ffi.cast('hoshopt_get', gp), ffi.cast('hoshopt_set', sp)
    local out = ffi.new('double[1]')
    local count = 0
    for _, o in ipairs(OPTIONS) do
        local key, kind = o[1], o[2]
        if get(key, out) == 1 then
            local current = tonumber(out[0])
            local id = 'yui.hoshino.' .. key
            local spec = {type = kind, label = o[3], mod = 'Hoshino', mod_id = 'yui.hoshino', description = o[7], gap = o[8] or nil}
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
                log('[Hoshino HUD] options: ' .. key .. ' not added: ' .. tostring(why))
            end
        end
    end
    log(('[Hoshino HUD] options: %d settings on the MODS tab'):format(count))
end

-- ---- her waiting grenades' markers --------------------------------------------------------------------------------
-- A grenade from C lands and waits unseen (its round's flight ends there), so each gets a marker: a small grenade, its
-- fuse's seconds, brighter when stuck to an enemy. Parts adapted from Chef Shared Loader by Th3chef
-- (github.com/Th3chef/Chef-Shared-Loader, src/loader.lua), as the Alva HUD has them, with Th3chef's permission: finding
-- the view camera (the camera nearest her view, hoshino.dll's hoshino_view) and Camera.world_to_screen.
-- hoshino.dll's hoshino_charges gives each (5 floats: x, y, z, fuse left, 1 stuck / 0 on the ground).
pcall(ffi.cdef, [[ typedef int (*hoshchg1)(unsigned int version, float *out, int max);
typedef int (*hoshview1)(unsigned int version, float *out); ]])
local MK = {fn = nil, buf = ffi.new('float[60]'), look = 0, failed = false}
local CAM = {unit = nil, list = nil, i = 0, retry = 0}
local VW = {fn = nil, buf = ffi.new('float[6]'), look = 0, checked = 0, told = 0}
local mk_t = 0
local function S() return rawget(_G, 'stingray') end
local function her_view(t)
    if not VW.fn then
        if t < VW.look then return nil end
        VW.look = t + 2
        local module = k32.hoshhud1_GetModuleHandleA('hoshino.dll')
        local proc = module ~= nil and k32.hoshhud1_GetProcAddress(module, 'hoshino_view') or nil
        if proc == nil then return nil end
        VW.fn = ffi.cast('hoshview1', proc)
    end
    if VW.fn(1, VW.buf) ~= 1 then return nil end
    return VW.buf[0], VW.buf[1], VW.buf[2]
end
local function cam_gap(s, u, hx, hy, hz)
    local okc, c = pcall(s.Unit.camera, u, 1)
    if not (okc and c) then return nil end
    local okp, p = pcall(s.Camera.world_position, c)
    if not (okp and p) then return nil end
    local x, y, z = s.Vector3.to_elements(p)
    if type(x) ~= 'number' then return nil end
    return math.sqrt((x - hx) ^ 2 + (y - hy) ^ 2 + (z - hz) ^ 2)
end
local function cam_unit(s, t)
    local hx, hy, hz = her_view(t)
    if not hx then return nil end
    if CAM.unit then
        local ok, alive = pcall(s.Unit.alive, CAM.unit)
        if ok and alive == true then
            if t < VW.checked then return CAM.unit end
            VW.checked = t + 1
            local gap = cam_gap(s, CAM.unit, hx, hy, hz)
            if gap and gap < 4 then return CAM.unit end
        end
        CAM.unit = nil
    end
    if not CAM.list then
        if t < CAM.retry then return nil end
        local okw, w = pcall(s.Application.main_world)
        if not (okw and w) then CAM.retry = t + 2; return nil end
        local oku, units = pcall(s.World.units, w)
        if not (oku and type(units) == 'table') then CAM.retry = t + 2; return nil end
        CAM.list, CAM.i, CAM.best, CAM.gap = units, 0, nil, nil
    end
    local last = math.min(#CAM.list, CAM.i + 500)
    for i = CAM.i + 1, last do
        local u = CAM.list[i]
        local oka, alive = pcall(s.Unit.alive, u)
        if oka and alive == true then
            local okn, n = pcall(s.Unit.num_cameras, u)
            if okn and type(n) == 'number' and n > 0 then
                local gap = cam_gap(s, u, hx, hy, hz)
                if gap and (not CAM.gap or gap < CAM.gap) then CAM.best, CAM.gap = u, gap end
            end
        end
    end
    CAM.i = last
    if last >= #CAM.list then
        local found = CAM.best and CAM.gap and CAM.gap < 4
        if VW.told < 3 then
            VW.told = VW.told + 1
            log(('[Hoshino HUD] camera: nearest to her view %s'):format(CAM.gap and ('%.1f m away%s'):format(CAM.gap, found and ' (taken)' or ' (too far)') or 'none'))
        end
        CAM.list = nil
        if found then CAM.unit = CAM.best; VW.checked = t + 1; return CAM.unit end
        CAM.retry = t + 2
    end
    return nil
end
local function view(d)
    local s = S()
    if type(s) ~= 'table' or not (s.Unit and s.Camera and s.Vector3 and s.Quaternion and s.World and s.Application) then return nil end
    local u = cam_unit(s, mk_t)
    if not u then return nil end
    local c = s.Unit.camera(u, 1)
    if not c then return nil end
    local cx, cy, cz = s.Vector3.to_elements(s.Camera.world_position(c))
    local fx, fy, fz = s.Vector3.to_elements(s.Quaternion.forward(s.Camera.world_rotation(c)))
    local W, H = d.width, d.height or (d.width * 9 / 16)
    local bw, bh = W, H
    if s.Application.back_buffer_size then
        local okb, a, b = pcall(s.Application.back_buffer_size)
        if okb and type(a) == 'number' and a > 0 then bw, bh = a, b end
    end
    return {s = s, c = c, cx = cx, cy = cy, cz = cz, fx = fx, fy = fy, fz = fz, W = W, H = H, kx = W / bw, ky = H / bh}
end
local function project(v, x, y, z)
    local ax, ay, az = x - v.cx, y - v.cy, z - v.cz
    if ax * v.fx + ay * v.fy + az * v.fz <= 0.5 then return nil end
    local sx, sy = v.s.Vector3.to_elements(v.s.Camera.world_to_screen(v.c, v.s.Vector3(x, y, z)))
    if type(sx) ~= 'number' then return nil end
    sx, sy = sx * v.kx, v.H - sy * v.ky
    if sx <= 0 or sx >= v.W or sy <= 0 or sy >= v.H then return nil end
    return sx, sy, math.sqrt(ax * ax + ay * ay + az * az)
end
local function charges_draw(d, dt)
    mk_t = mk_t + dt
    if MK.failed then return end
    if not MK.fn then
        if mk_t < MK.look then return end
        MK.look = mk_t + 2
        local module = k32.hoshhud1_GetModuleHandleA('hoshino.dll')
        local proc = module ~= nil and k32.hoshhud1_GetProcAddress(module, 'hoshino_charges') or nil
        if proc == nil then return end
        MK.fn = ffi.cast('hoshchg1', proc)
    end
    local n = MK.fn(1, MK.buf, 12)
    if n <= 0 then return end
    local v = view(d)
    if not v then return end
    local sc = d.scale or 1
    for i = 0, n - 1 do
        local x, y, z, fuse, stuck = MK.buf[i * 5], MK.buf[i * 5 + 1], MK.buf[i * 5 + 2], MK.buf[i * 5 + 3], MK.buf[i * 5 + 4]
        local sx, sy, dist = project(v, x, y, z + 0.25)
        if sx and dist < 120 then
            local col = stuck > 0.5 and rgba(ELECTRIC, 0.95) or rgba(YELLOW, 0.85)
            local half = 6 * sc
            local tk = math.max(1, 2 * sc)
            -- a small grenade: its body, its cap and a diamond under it pointing at the spot
            d:rect(sx - half, sy - half, 2 * half, tk, col, 6); d:rect(sx - half, sy + half - tk, 2 * half, tk, col, 6)
            d:rect(sx - half, sy - half, tk, 2 * half, col, 6); d:rect(sx + half - tk, sy - half, tk, 2 * half, col, 6)
            d:rect(sx - half * 0.4, sy - half - 3 * sc, half * 0.8, 3 * sc, col, 6)
            d:rect(sx - tk / 2, sy + half, tk, 5 * sc, col, 6)
            d:text(('%.0f'):format(math.ceil(fuse)), sx, sy + half + 6 * sc, {size = 13 * sc, colour = col, z = 6, align = 'center'})
        end
    end
end

local overlay = hd2.ui.overlay({id = 'kit', owner = OWNER})
overlay:draw(function(d, dt)
    dt = tonumber(dt) or 0
    gfl2_step(dt)
    pcall(lang_table)   -- the game's language to hoshino.dll too, for her options screen outside missions
    if not O.failed then
        local okO, errO = pcall(options_step, dt)
        if not okO then O.failed = true; log('[Hoshino HUD] options failed: ' .. tostring(errO)) end
    end
    if not find(dt) then return end
    if state.in_mission == 0 then return end
    if not MK.failed then
        local okM, errM = pcall(charges_draw, d, dt)
        if not okM then MK.failed = true; log('[Hoshino HUD] grenade markers failed, off for this session: ' .. tostring(errM)) end
    end
    status_bar(d)
    local okL, box = pcall(list_box, d, dt)
    if not okL then L.on = false; log('[Hoshino HUD] following the list failed, abilities always shown: ' .. tostring(box)); box = nil end
    if box == false then                 -- the list is closed: the skills on cooldown only, under where the open list ends
        if X.always then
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

log('[Hoshino HUD] ready (waiting for Hoshino)')
