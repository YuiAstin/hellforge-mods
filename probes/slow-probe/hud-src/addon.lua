-- Slow Probe, its Lua half (mods/yui/slow_probe): research for Mostima. slow_probe.dll picks the enemies in its zone
-- and says each frame whether their pose is held (slow_state().pose_hold); this finds each one's unit in the game's Lua
-- and switches its animation state machine off while the pose is held and on again while it is let go (the pulse). The
-- way a held enemy's unit is found (by the unit object's address, or its id, learned once from the player's own unit;
-- else by place among units of rare types) and the rare-type rule (reading the place of a mass-instanced unit has
-- crashed the game: Exo Autopilot's finding, marti) are W's (mods/w/hud-src/w_hud.lua). Logs through slow_probe.dll.
local OWNER = 'mods/yui/slow_probe'

local ffi = require('ffi')
pcall(ffi.cdef, [[
typedef struct sp1_target { uint32_t entity, unit; uint64_t object; float pos[3]; } sp1_target;
typedef struct sp1_state { uint32_t version, seq, count, pose_hold, rare_max, in_mission; uint32_t player_unit, pad;
    uint64_t player_object; float player_pos[3], share; sp1_target t[48]; } sp1_state;
typedef int (*sp1_log)(unsigned int version, const char *text);
void *sp1_GetModuleHandleA(const char *name) __asm__("GetModuleHandleA");
void *sp1_GetProcAddress(void *module, const char *name) __asm__("GetProcAddress");
]])
local k32 = ffi.load('kernel32')

local state, logfn, pending, lines = nil, nil, {}, 0
local function log(m)
    m = tostring(m)
    lines = lines + 1
    if lines > 2000 then return end
    pcall(print, '[Slow Probe] ' .. m)
    if logfn then pcall(logfn, 1, m) elseif #pending < 100 then pending[#pending + 1] = m end
end
local find_wait = 0
local function connect(dt)
    if state ~= nil then return state end
    find_wait = find_wait - dt
    if find_wait > 0 then return nil end
    find_wait = 2
    local module = k32.sp1_GetModuleHandleA('slow_probe.dll')
    if module == nil then return nil end
    local p1, p2 = k32.sp1_GetProcAddress(module, 'slow_state'), k32.sp1_GetProcAddress(module, 'slow_log')
    if p1 == nil or p2 == nil then return nil end
    local s = ffi.cast('sp1_state *(*)(void)', p1)()
    if s == nil or s.version ~= 1 then return nil end
    logfn = ffi.cast('sp1_log', p2)
    state = s
    for _, m in ipairs(pending) do pcall(logfn, 1, m) end
    pending = {}
    log('connected to the DLL')
    return state
end

local function S_() return rawget(_G, 'stingray') end
local RI
local function upos(s, u)
    if not RI then
        local okI, off = pcall(function() return s.Script.index_offset() end)
        RI = okI and type(off) == 'number' and off or 1
    end
    local okP, v = pcall(s.Unit.world_position, u, RI)
    if not okP or not v then return nil end
    local x, y, z = s.Vector3.to_elements(v)
    return x, y, z
end
local function uptr(u)
    local okF, str = pcall(string.format, '%p', u)
    local hex = okF and type(str) == 'string' and (str:match('0x(%x+)') or str:match('^(%x+)$')) or nil
    if not hex then
        local okT, text = pcall(tostring, u)
        hex = okT and type(text) == 'string' and text:match('0x(%x+)') or nil
    end
    return hex and tonumber(hex, 16) or nil
end
local function rare_units(s, all, most)
    local res, count = {}, {}
    for i, u in ipairs(all) do
        local okR, r = pcall(s.Unit.resource_name, u)
        r = okR and tostring(r) or '?'
        res[i] = r
        count[r] = (count[r] or 0) + 1
    end
    local out = {}
    for i, u in ipairs(all) do if res[i] ~= '?' and count[res[i]] <= most then out[#out + 1] = u end end
    return out
end
local function has_machine(s, u)
    local okH, has = pcall(s.Unit.has_animation_state_machine, u)
    return okH and has == true
end
local mode, shift, low, high = nil, 0, 0, 0
local function learn_mode(s, st, rare)
    local px, py, pz = st.player_pos[0], st.player_pos[1], st.player_pos[2]
    local anchor, best = nil, 0.09
    for _, u in ipairs(rare) do
        local x, y, z = upos(s, u)
        if x then
            local d2 = (x - px) ^ 2 + (y - py) ^ 2 + (z - pz) ^ 2
            if d2 < best and has_machine(s, u) then anchor, best = u, d2 end
        end
    end
    if not anchor then return end
    local P, U, O = uptr(anchor), st.player_unit, tonumber(st.player_object)
    if P and P == O then mode = 'object'
    elseif P then
        for k = 0, 24 do
            if math.floor(P / 2 ^ k) % 2 ^ 32 == U then mode, shift, low, high = 'id', k, P % 2 ^ k, math.floor(P / 2 ^ (k + 32)) break end
        end
    end
    if mode == nil then mode = false end
    log('a Lua unit value ' .. (mode == 'object' and 'is the unit object\'s address' or mode == 'id' and ('holds the unit id at bit ' .. shift) or
        'is neither: units are found by place only'))
end

local held = {}        -- entity -> {u = unit or nil, off = bool}
-- 0.1.6 (Yui: at a 70% hold their animation plays at normal speed, only their movement is slowed; the state machine
-- switched off does not stop the pose): for the first 3 enemies held, 8 frames of what Unit.animation_get_state gives, and whether the machine was off, to find the animation's time and slow it ourselves
local dumped, dumping = 0, nil
local function nums(...)
    local n, out = select('#', ...), {}
    for i = 1, math.min(n, 40) do
        local v = select(i, ...)
        out[#out + 1] = type(v) == 'number' and (v == math.floor(v) and tostring(v) or ('%.3f'):format(v)) or tostring(v)
    end
    return n, table.concat(out, ' ')
end
local function dump_frame(s)
    local d = dumping
    if not d then return end
    local okA, alive = pcall(s.Unit.alive, d.u)
    if not okA or alive ~= true then dumping = nil; return end
    local n, text = nums(pcall(s.Unit.animation_get_state, d.u))
    local line = ('anim dump %d.%d (machine %s): get_state -> %d values: %s'):format(d.no, d.frame, d.h.off and 'off' or 'on', n - 1, text)
    -- 0.1.7: animation_layer_info(unit, 0) crashed the game (0.1.6: helldivers2.exe+0x41185e reading past a table,
    -- index -1: layers count from 1 in the game's Lua); not called now
    if d.frame == 0 then
        line = line .. ' | update_animations ' .. type(s.Unit.update_animations) .. ', blender ' .. type(s.Unit.animation_blender_component)
    end
    log(line)
    d.frame = d.frame + 1
    if d.frame >= 8 then dumping = nil end
end
local last_seq, can = -1, nil
-- 0.1.9: animation speed variables. The Helldiver's graph has attack_speed, read as playback speed (Ascalon's faster
-- melee; JumpTest found it by name with Unit.animation_find_variable: an index, 0 when absent). Each enemy type held is
-- scanned once for these names and what it has is logged; a held enemy's playback-speed ones (SPEED) are set to
-- (1 - share) of their value while held and put back when let go, so with mode B (the place held in pulses) it should
-- move and animate slower
local NAMES = {'attack_speed', 'anim_speed', 'animation_speed', 'playback_speed', 'play_speed', 'time_scale', 'timescale',
    'speed_scale', 'speed_multiplier', 'speed_mult', 'anim_rate', 'animation_rate', 'rate', 'speed', 'global_speed',
    'anim_speed_mult', 'move_speed', 'walk_speed', 'run_speed', 'locomotion_speed', 'movement_speed', 'move_anim_speed',
    'turn_speed', 'aim_speed', 'fire_rate', 'reload_speed', 'melee_speed', 'charge_speed', 'speed_modifier', 'slowdown',
    'slow', 'slowed', 'frozen', 'stun', 'stagger', 'stagger_strength', 'hit_react', 'move_angle', 'velocity', 'move_blend'}
local SPEED = {attack_speed = true, anim_speed = true, animation_speed = true, playback_speed = true, play_speed = true,
    time_scale = true, timescale = true, speed_scale = true, speed_multiplier = true, speed_mult = true, anim_rate = true,
    animation_rate = true, rate = true, global_speed = true, anim_speed_mult = true, move_anim_speed = true}
-- 0.2.0 (0.1.9 played: the bugs' graphs have only move_speed, turn_speed, move_angle; no playback speed): move_speed
-- and turn_speed, which pick the walk cycle and its pace, are scaled to (1 - share) every frame on a held enemy, so its
-- legs keep pace with the slowed movement. If the game does not write them again in a frame, the value read back is the
-- one written: then the last value the game wrote is scaled instead (no compounding), and that is counted ("kept")
local EACH = {'move_speed', 'turn_speed'}
local scanned, varsets, fresh_n, kept_n = {}, 0, 0, 0
local idx_of = {}      -- resource -> {name -> index}
local function vars_of(s, u)
    local okR, r = pcall(s.Unit.resource_name, u)
    r = okR and tostring(r) or '?'
    local v = scanned[r]
    if v then return v end
    v = {}
    local found = {}
    for _, name in ipairs(NAMES) do
        local okF, idx = pcall(s.Unit.animation_find_variable, u, name)
        if okF and idx and idx ~= 0 then
            local okG, val = pcall(s.Unit.animation_get_variable, u, idx)
            found[#found + 1] = ('%s=%s'):format(name, okG and (type(val) == 'number' and ('%.2f'):format(val) or tostring(val)) or '?')
            if SPEED[name] then v[#v + 1] = name end
        end
    end
    scanned[r] = v
    log(('animation variables of %s: %s'):format(r, #found > 0 and table.concat(found, ' ') or 'none of the ' .. #NAMES .. ' names'))
    return v
end
local function each_frame(s, h, factor)
    if not h.u then return end
    local okR, r = pcall(s.Unit.resource_name, h.u)
    r = okR and tostring(r) or '?'
    local ix = idx_of[r]
    if not ix then
        ix = {}
        for _, name in ipairs(EACH) do
            local okF, i = pcall(s.Unit.animation_find_variable, h.u, name)
            if okF and i and i ~= 0 then ix[name] = i end
        end
        idx_of[r] = ix
    end
    h.each = h.each or {}
    for name, i in pairs(ix) do
        local okG, v = pcall(s.Unit.animation_get_variable, h.u, i)
        if okG and type(v) == 'number' then
            local e = h.each[name] or {}
            h.each[name] = e
            local raw
            if e.wrote and v == e.wrote then raw = e.raw; kept_n = kept_n + 1 else raw = v; fresh_n = fresh_n + 1 end
            local w = raw * factor
            if pcall(s.Unit.animation_set_variable, h.u, i, w) then e.raw, e.wrote = raw, w end
        end
    end
end
local function each_restore(s, h)
    if not h.each then return end
    local okA, alive = pcall(s.Unit.alive, h.u)
    if okA and alive == true then
        local okR, r = pcall(s.Unit.resource_name, h.u)
        local ix = idx_of[okR and tostring(r) or '?'] or {}
        for name, e in pairs(h.each) do if ix[name] and e.raw then pcall(s.Unit.animation_set_variable, h.u, ix[name], e.raw) end end
    end
    h.each = nil
end
local function slow_vars(s, h, factor)
    if not h.u or h.vars then return end
    h.vars = {}
    for _, name in ipairs(vars_of(s, h.u)) do
        local okF, idx = pcall(s.Unit.animation_find_variable, h.u, name)
        local okG, was = pcall(s.Unit.animation_get_variable, h.u, idx)
        if okF and idx and idx ~= 0 and okG and type(was) == 'number' and pcall(s.Unit.animation_set_variable, h.u, idx, was * factor) then
            h.vars[#h.vars + 1] = {idx = idx, was = was}
            varsets = varsets + 1
        end
    end
end
local function restore_vars(s, h)
    if not h.vars then return end
    local okA, alive = pcall(s.Unit.alive, h.u)
    if okA and alive == true then for _, v in ipairs(h.vars) do pcall(s.Unit.animation_set_variable, h.u, v.idx, v.was) end end
    h.vars = nil
end
local toggles, fails, flips, frames, report_t, last_hold, fail_told = 0, 0, 0, 0, 0, nil, 0
local function set_off(s, h, off)
    if not h.u or h.off == off then return end
    local f = off and s.Unit.disable_animation_state_machine or s.Unit.enable_animation_state_machine
    local okF, err = pcall(f, h.u)
    if okF then h.off = off; toggles = toggles + 1
    else
        fails = fails + 1
        if fail_told < 5 then fail_told = fail_told + 1; log('a switch failed: ' .. tostring(err)) end
    end
end
local function sync(s, st)
    last_seq = st.seq
    local want, fresh = {}, {}
    for k = 0, st.count - 1 do
        local t = st.t[k]
        want[t.entity] = true
        if not held[t.entity] then fresh[#fresh + 1] = {e = t.entity, unit = t.unit, object = tonumber(t.object), x = t.pos[0], y = t.pos[1], z = t.pos[2]} end
    end
    for e, h in pairs(held) do
        if not want[e] then
            local okA, alive = pcall(s.Unit.alive, h.u)
            if h.off and okA and alive == true then pcall(s.Unit.enable_animation_state_machine, h.u) end
            restore_vars(s, h)
            each_restore(s, h)
            held[e] = nil
        end
    end
    if #fresh == 0 then return end
    local okW, w = pcall(s.Application.main_world)
    if not okW or not w then return end
    local okU, all = pcall(s.World.units, w)
    if not okU or type(all) ~= 'table' then return end
    local rare = nil
    if mode == nil then rare = rare_units(s, all, st.rare_max); learn_mode(s, st, rare) end
    local found = 0
    if mode then
        local byptr = {}
        for _, u in ipairs(all) do local p = uptr(u); if p then byptr[p] = u end end
        for _, t in ipairs(fresh) do
            local key = mode == 'object' and t.object or (high * 2 ^ (shift + 32) + t.unit * 2 ^ shift + low)
            local u = key and byptr[key]
            if u then t.u = u; found = found + 1 end
        end
    end
    if found < #fresh then
        rare = rare or rare_units(s, all, st.rare_max)
        for _, u in ipairs(rare) do
            local x, y, z = upos(s, u)
            if x then
                for _, t in ipairs(fresh) do
                    if not t.u and (x - t.x) ^ 2 + (y - t.y) ^ 2 + (z - t.z) ^ 2 < 0.25 and has_machine(s, u) then t.u = u; found = found + 1 break end
                end
            end
        end
    end
    for _, t in ipairs(fresh) do held[t.e] = {u = (t.u and has_machine(s, t.u)) and t.u or nil, off = false} end
    log(('%d new held (%d units found), %d in all'):format(#fresh, found, st.count))
end
local function step(dt)
    local st = connect(dt)
    if not st then return end
    local s = S_()
    if type(s) ~= 'table' or not (s.Unit and s.World and s.Application and s.Vector3) then return end
    if can == nil then
        can = type(s.Unit.disable_animation_state_machine) == 'function' and type(s.Unit.enable_animation_state_machine) == 'function'
        if not can then log('Unit.disable_animation_state_machine / enable_animation_state_machine are not in this game\'s Lua: no pose pulse') end
    end
    if not can then return end
    if st.seq ~= last_seq then sync(s, st) end
    local off = st.pose_hold ~= 0
    if off ~= last_hold then flips = flips + 1; last_hold = off end
    for _, h in pairs(held) do set_off(s, h, off); slow_vars(s, h, math.max(0.05, 1 - st.share))
        -- 0.2.1: the DLL slows the animation itself (state.pad 1): then move_speed is left as the game sets it
        if st.pad == 0 then each_frame(s, h, math.max(0.05, 1 - st.share)) else each_restore(s, h) end
    end
    -- 0.1.8: the dump is off: 0.1.7 crashed right after the first frame of it; animation_get_state gave 23 whole
    -- numbers (true 11 0 0 24 1 4 0 2 0 0 10 4 0 5 2 5 1 1 0 0 1 0 2: states, no time to slow) and Unit has no
    -- update_animations
    frames = frames + 1
    report_t = report_t + dt
    if report_t >= 2 then
        local n, nu = 0, 0
        for _, h in pairs(held) do n = n + 1; if h.u then nu = nu + 1 end end
        if n > 0 then log(('pose: %d held (%d with a unit), %d switches, %d failed, the pulse changed %d times, in %d frames (%.0f fps); speed variables set %d; move/turn speed scaled: %d fresh from the game, %d kept from our write'):format(n, nu, toggles, fails, flips, frames, frames / report_t, varsets, fresh_n, kept_n)) end
        varsets, fresh_n, kept_n = 0, 0, 0
        toggles, fails, flips, frames, report_t = 0, 0, 0, 0, 0
    end
end

local ok, hd2 = pcall(require, 'mods/skyeshade/hd2runtime')
if not ok or type(hd2) ~= 'table' or type(hd2.ui) ~= 'table' or type(hd2.ui.overlay) ~= 'function' then
    log('HD2Runtime with hd2.ui.overlay is not available: no pose pulse (' .. tostring(hd2) .. ')')
    return
end
local overlay = hd2.ui.overlay({id = 'slow_probe', owner = OWNER})
local failed = false
overlay:draw(function(d, dt)
    if failed then return end
    local okS, err = pcall(step, tonumber(dt) or 0)
    if not okS then failed = true; log('failed, off for this session: ' .. tostring(err)) end
end)
log('ready (waiting for slow_probe.dll)')
