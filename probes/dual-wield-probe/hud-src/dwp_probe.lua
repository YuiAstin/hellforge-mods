-- Dual Wield Probe (mods/yui/dual_wield_probe): research, not for release. Changes nothing.
-- Logs, to DualWieldProbe.log beside Bingus' own: the engine's Lua API (stingray.World, Unit, ... function names), the
-- engine unit that is this machine's Helldiver (the unit nearest the position dual_wield_probe.dll reports), the hand
-- node names it answers to, and the units around it (the weapon it holds). Twice per mission, 15 s and 45 s in.
-- Requires Bingus Shared Loader and HD2Runtime (its overlay is only the per-frame hook here).
local OWNER = 'mods/yui/dual_wield_probe'

local sink, sink_tried
local function log(message)
    pcall(print, message)
    if not sink_tried then
        sink_tried = true
        local ok, result = pcall(function() return CowboyBingusModLoader.open_log('DualWieldProbe.log') end)
        if ok then sink = result end
    end
    if sink then
        if not pcall(function() sink:write(message .. '\n'); if sink.flush then sink:flush() end end) then sink = nil end
    end
end

local ok, hd2 = pcall(require, 'mods/skyeshade/hd2runtime')
if not ok or type(hd2) ~= 'table' or type(hd2.ui) ~= 'table' or type(hd2.ui.overlay) ~= 'function' then
    log('[DWP] HD2Runtime with hd2.ui.overlay is not available: ' .. tostring(hd2))
    return
end

local ffi = require('ffi')
pcall(ffi.cdef, [[
typedef struct dwp7_state { uint32_t version, in_mission, avatar, weapon; float pos[3]; uint32_t ok; float weapon_pos[3]; uint32_t weapon_ok; uint64_t weapon_resource; uint32_t avatar_unit, weapon_unit; uint64_t avatar_object, weapon_object; float muzzle_pos[3], muzzle_dir[3]; uint32_t muzzle_seq, muzzle_ok; uint32_t second, second_unit; } dwp7_state;
void *dwp1_GetModuleHandleA(const char *name) __asm__("GetModuleHandleA");
void *dwp1_GetProcAddress(void *module, const char *name) __asm__("GetProcAddress");
typedef struct dwp4_mbi { void *base, *alloc_base; uint32_t alloc_protect; uint16_t partition; uint64_t size; uint32_t state, protect, type; } dwp4_mbi;
size_t dwp4_VirtualQuery(const void *addr, dwp4_mbi *info, size_t len) __asm__("VirtualQuery");
int16_t dwp6_GetAsyncKeyState(int key) __asm__("GetAsyncKeyState");
]])
local k32 = ffi.load('kernel32')
local u32 = ffi.load('user32')

local state, find_wait = nil, 0
local function find(dt)
    if state then return state end
    find_wait = find_wait - dt
    if find_wait > 0 then return nil end
    find_wait = 2
    local m = k32.dwp1_GetModuleHandleA('dual_wield_probe.dll')
    if m == nil then return nil end
    local p = k32.dwp1_GetProcAddress(m, 'dwp_state')
    if p == nil then return nil end
    local fn = ffi.cast('dwp7_state *(*)(void)', p)
    state = {fn = fn}
    log('[DWP] connected to dual_wield_probe.dll')
    return state
end

local S = rawget(_G, 'stingray')
local RI = (function() local okx, off = pcall(function() return S.Script.index_offset() end) return okx and type(off) == 'number' and off or 1 end)()
local function vec(v)
    if v == nil then return nil end
    local okv, x, y, z = pcall(function() return S.Vector3.to_elements(v) end)
    if okv and x then return x, y, z end
    local ok2, a, b, c = pcall(function() return v.x, v.y, v.z end)
    if ok2 and a then return a, b, c end
    return nil
end
local function fmt(x, y, z) if not x then return '(?)' end return ('(%.2f, %.2f, %.2f)'):format(x, y, z) end

local function api()
    for _, group in ipairs({'World', 'Unit', 'SceneGraph', 'Application', 'Actor', 'Mesh', 'Material', 'Script', 'Matrix4x4', 'Quaternion'}) do
        local t = S and S[group]
        if type(t) == 'table' then
            local names = {}
            for k, v in pairs(t) do if type(v) == 'function' then names[#names + 1] = tostring(k) end end
            table.sort(names)
            log(('[DWP] stingray.%s: %d functions: %s'):format(group, #names, table.concat(names, ' ')))
        else
            log(('[DWP] stingray.%s: %s'):format(group, type(t)))
        end
    end
end

local HANDS = {'j_lefthand', 'j_righthand', 'j_hand_l', 'j_hand_r', 'j_l_hand', 'j_r_hand', 'lefthand', 'righthand', 'LeftHand',
    'RightHand', 'hand_l', 'hand_r', 'l_hand', 'r_hand', 'Bip01 L Hand', 'Bip01 R Hand', 'j_leftweapon', 'j_rightweapon',
    'a_weapon', 'a_weapon_l', 'a_weapon_r', 'ap_weapon', 'weapon', 'j_weapon', 'j_weapon_l', 'j_weapon_r', 'j_lefthandweapon',
    'j_righthandweapon', 'j_leftforearm', 'j_rightforearm', 'j_spine', 'j_hips', 'j_head', 'root_point', 'ap_hand_l', 'ap_hand_r',
    'att_hand_l', 'att_hand_r', 'j_leftwrist', 'j_rightwrist', 'j_l_wrist', 'j_r_wrist', 'muzzle', 'fx_muzzle', 'j_muzzle'}

local function try(f, ...) if type(f) ~= 'function' then return nil end local okc, a, b = pcall(f, ...) if okc then return a, b end return nil end

local function probe(tag)
    local s = state.fn()
    log(('[DWP] ---- 0.6.1 %s: avatar %d at %s (%s), weapon %d %s at %s (%s)'):format(tag, s.avatar, fmt(s.pos[0], s.pos[1], s.pos[2]),
        s.ok ~= 0 and 'read' or 'NOT read', s.weapon, ('%08X%08X'):format(tonumber(s.weapon_resource / 4294967296ULL), tonumber(s.weapon_resource % 4294967296ULL)), fmt(s.weapon_pos[0], s.weapon_pos[1], s.weapon_pos[2]),
        s.weapon_ok ~= 0 and 'read' or 'NOT read'))
    if not S then log('[DWP] no stingray global') return end
    
    if tag == 'first look' then
        local names = {}
        for k, v in pairs(S.Unit) do if type(v) == 'function' then names[#names + 1] = tostring(k) end end
        table.sort(names)
        for i = 1, #names, 40 do log('[DWP] Unit (cont.): ' .. table.concat(names, ' ', i, math.min(#names, i + 39))) end
    end
    local w = try(S.Application.main_world)
    if not w then log('[DWP] no main world') return end
    -- no walk over World.units (an invalid unit in that list crashed 0.1.0): the two units by their ids only
    -- unit_by_id with the scene graph's unit id crashed 0.1.1: the Lua values are matched instead by their text
    -- ("userdata: 0x...") against the unit objects the DLL found, with no engine call on any other unit
    local units = try(S.World.units, w)
    if type(units) ~= 'table' then log('[DWP] World.units gave ' .. type(units)) return end
    local sample = {}
    for i = 1, math.min(4, #units) do sample[#sample + 1] = tostring(units[i]) .. ' (' .. type(units[i]) .. ')' end
    log(('[DWP] %d units; the first: %s'):format(#units, table.concat(sample, ', ')))
    local function hex(v) return ('%08x%08x'):format(tonumber(v / 4294967296ULL), tonumber(v % 4294967296ULL)) end
    -- A Lua unit is a light userdata whose value is the scene unit id times four (Ascalon's finding, the Optical
    -- Cloak Pack's before it): matched against the ids the DLL found, with no memory read and no engine call.
    local function handle_id(u)
        local okc, h = pcall(ffi.cast, 'uintptr_t', u)
        local v = okc and tonumber(h) or nil
        return v and math.floor(v / 4) or nil
    end
    local idx = {}
    for i, u in ipairs(units) do local hid = handle_id(u); if hid then idx[hid] = u end end
    for i = 1, math.min(4, #units) do log(('[DWP]   unit %d: %s, id %s'):format(i, tostring(units[i]), tostring(handle_id(units[i])))) end
    local function find_unit(object, near, id)
        local u = idx[id]
        if u == nil then return nil end
        return u, tostring(u)
    end
    local function look(label, id, object, guess_hands)
        local u, hash = find_unit(object, label == 'weapon' and s.weapon_pos or s.pos, id)
        log(('[DWP] %s: unit id %08X, object %s -> %s'):format(label, id, hex(object), tostring(hash)))
        if u == nil then return nil end
        local alive = try(S.Unit.alive, u)
        log(('[DWP]   alive %s, nodes %s, meshes %s, resource %s, debug name %s, id %s'):format(tostring(alive),
            tostring(try(S.Unit.num_scene_graph_items, u)), tostring(try(S.Unit.num_meshes, u)), tostring(try(S.Unit.resource_name, u)),
            tostring(try(S.Unit.debug_name, u)), tostring(try(S.Unit.id, u))))
        local nsg = try(S.Unit.num_scene_graph_items, u)
        if type(nsg) ~= 'number' or nsg < 1 or nsg > 10000 then log('[DWP]   no scene graph: nothing more asked of it') return u end
        local x, y, z = vec(try(S.Unit.world_position, u, RI))
        log('[DWP]   root at ' .. fmt(x, y, z))
        local parent, pnode = try(S.Unit.scene_graph_parent, u, 1)
        log(('[DWP]   scene graph parent %s %s'):format(tostring(parent), tostring(pnode)))
        if guess_hands then
            local found = {}
            for _, name in ipairs(HANDS) do
                if try(S.Unit.has_node, u, name) then
                    local idx = try(S.Unit.node, u, name)
                    local hx, hy, hz = vec(try(S.Unit.world_position, u, idx))
                    found[#found + 1] = ('%s=%s %s'):format(name, tostring(idx), fmt(hx, hy, hz))
                end
            end
            log('[DWP]   nodes found: ' .. (#found > 0 and table.concat(found, '; ') or 'none of the guessed names'))
        end
        return u
    end
    local me = look('Helldiver', tonumber(s.avatar_unit), s.avatar_object, true)
    local gun = look('weapon', tonumber(s.weapon_unit), s.weapon_object, true)
    -- what is drawn of the weapon: the units the engine links under it (first child +0x1D8, next sibling +0x1E0, the
    -- id at +8), the way Ascalon finds her gear; each read only where Windows says the memory is readable
    local mbi = ffi.new('dwp4_mbi')
    local function readable(addr)
        if addr < 0x10000ULL or addr > 0x7FFFFFFFFFFFULL then return false end
        if k32.dwp4_VirtualQuery(ffi.cast('void *', addr), mbi, ffi.sizeof(mbi)) == 0 then return false end
        if mbi.state ~= 0x1000 or bit.band(mbi.protect, 0x101) ~= 0 then return false end
        return addr + 8 <= ffi.cast('uint64_t', mbi.base) + mbi.size
    end
    local function qword(addr) if not readable(addr) then return nil end return ffi.cast('uint64_t *', addr)[0] end
    local kids = {}
    local function children(label, object, depth)
        if depth > 3 or object == 0 then return end
        local child = qword(ffi.cast('uint64_t', object) + 0x1D8)
        for guard = 1, 64 do
            if not child or child == 0 then break end
            local idw = qword(child + 8)
            local cid = idw and tonumber(bit.band(idw, 0xFFFFFFFFULL))
            local u = cid and idx[cid]
            if not u then log(('[DWP]   %s child %s: id %s is not a unit in the world: stop'):format(label, hex(child), tostring(cid))) break end
            local found = {}
            for _, name in ipairs(HANDS) do if try(S.Unit.has_node, u, name) then found[#found + 1] = name end end
            log(('[DWP]   %s%s child %08X: %s, resource %s, meshes %s, nodes %s, named nodes: %s'):format(('  '):rep(depth), label, cid,
                tostring(u), tostring(try(S.Unit.resource_name, u)), tostring(try(S.Unit.num_meshes, u)),
                tostring(try(S.Unit.num_scene_graph_items, u)), #found > 0 and table.concat(found, ' ') or '-'))
            if depth == 0 then kids[#kids + 1] = u end
            children(label, child, depth + 1)
            child = qword(child + 0x1E0)
        end
    end
    children('weapon', s.weapon_object, 0)
    return w, me, gun, kids
end


-- 0.2.0: a second copy of the held weapon, linked to the Helldiver's left hand. Its attachment units are spawned too
-- and linked to the copy at the node of the original that each original attachment sits on (found by position).
-- Nothing is fired yet. The copy is destroyed when the Helldiver's unit is gone; at mission end the world takes it.
local REAL = {id = 0, unit = nil, told = 0}   -- 0.6.1: declared before unmount uses it
local MOUNT = {units = {}, me = nil, w = nil, gun = nil, hand = nil, rhand = nil, told = false}
local function spawn_like(w, u, where, rot)
    local res = try(S.Unit.resource_name, u)
    if res == nil then return nil, 'no resource name' end
    local okc, c = pcall(S.World.spawn_unit, w, res, where, rot)
    if okc and c then return c end
    return nil, tostring(c)
end
local function link(w, child, parent, node)
    local ok5, e5 = pcall(S.World.link_unit, w, child, RI, parent, node)
    if ok5 then return true, '5 args' end
    local ok4, e4 = pcall(S.World.link_unit, w, child, parent, node)
    if ok4 then return true, '4 args' end
    return false, tostring(e5) .. ' / ' .. tostring(e4)
end
local function dist(a, b)
    local ax, ay, az = vec(a); local bx, by, bz = vec(b)
    if not ax or not bx then return 1e9 end
    return math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2 + (az - bz) ^ 2)
end
local function mount(w, me, gun, kids)
    if not (w and me and gun) then log('[DWP] mount: the Helldiver or the weapon was not found: nothing spawned') return end
    if not S.World.spawn_unit or not S.World.link_unit then log('[DWP] mount: World.spawn_unit or link_unit is missing') return end
    local hand = try(S.Unit.node, me, 'l_hand')
    if not hand then log('[DWP] mount: no l_hand node') return end
    local hp, grot = try(S.Unit.world_position, me, hand), try(S.Unit.world_rotation, gun, RI)
    local copy, why = spawn_like(w, gun, hp, grot)
    if not copy then log('[DWP] mount: the weapon copy did not spawn: ' .. why) return end
    MOUNT.units, MOUNT.me, MOUNT.w, MOUNT.gun, MOUNT.hand, MOUNT.rhand, MOUNT.told = {copy}, me, w, gun, hand, try(S.Unit.node, me, 'r_hand'), false
    MOUNT.mode, MOUNT.btold, MOUNT.failed, MOUNT.muzzle, MOUNT.mtold = 'hand', false, false, nil, false
    local okl, how = link(w, copy, me, hand)
    log(('[DWP] mount: weapon copy %s spawned; linked to l_hand (%d): %s (%s)'):format(tostring(copy), hand, tostring(okl), how))
    local gn = try(S.Unit.num_scene_graph_items, gun) or 0
    for i, k in ipairs(kids) do
        local kp = try(S.Unit.world_position, k, RI)
        local best, bd = RI, 1e9
        for n = RI, RI + gn - 1 do
            local d = dist(kp, try(S.Unit.world_position, gun, n))
            if d < bd then best, bd = n, d end
        end
        local c, cwhy = spawn_like(w, k, try(S.Unit.world_position, copy, best), try(S.Unit.world_rotation, k, RI))
        if c then
            MOUNT.units[#MOUNT.units + 1] = c
            if try(S.Unit.has_node, c, 'muzzle') then MOUNT.muzzle, MOUNT.mnode = c, try(S.Unit.node, c, 'muzzle'); MOUNT.rmuzzle = k end
            local okk, khow = link(w, c, copy, best)
            log(('[DWP] mount: attachment %d %s on node %d (%.3f m off on the original): linked %s (%s)'):format(i, tostring(c), best, bd, tostring(okk), khow))
        else
            log(('[DWP] mount: attachment %d did not spawn: %s'):format(i, cwhy))
        end
    end
    log('[DWP] mount: the copy\'s muzzle ' .. (MOUNT.muzzle and ('is on ' .. tostring(MOUNT.muzzle) .. ' node ' .. tostring(MOUNT.mnode)) or 'was not found: it will not fire'))
    log(('[DWP] mount: copy root %s, l_hand %s; original root %s, r_hand %s'):format(
        fmt(vec(try(S.Unit.world_position, copy, RI))), fmt(vec(try(S.Unit.world_position, me, hand))),
        fmt(vec(try(S.Unit.world_position, gun, RI))), fmt(vec(try(S.Unit.world_position, me, try(S.Unit.node, me, 'r_hand') or RI)))))
end
local function unmount(why)
    if #MOUNT.units == 0 then return end
    local n = 0
    if why ~= 'mission over' then
        for i = #MOUNT.units, 1, -1 do
            local u = MOUNT.units[i]
            if try(S.Unit.alive, u) == true then pcall(S.World.unlink_unit, MOUNT.w, u); if pcall(S.World.destroy_unit, MOUNT.w, u) then n = n + 1 end end
        end
    end
    log(('[DWP] mount removed (%s): %d unit(s) destroyed'):format(why, n))
    local st = state and state.fn()
    if st then st.muzzle_ok = 0 end
    REAL.me = MOUNT.me or REAL.me
    MOUNT.units, MOUNT.me, MOUNT.w, MOUNT.gun = {}, nil, nil, nil
end

-- 0.2.1: every frame the copy is turned to point where the real weapon points, and set at the left hand with the
-- right hand's grip offset mirrored (the weapon's own x axis flipped). Its link pose is local to l_hand:
-- local rotation = inverse(hand rotation) * wanted rotation; local position = inverse(hand rotation) * (wanted - hand).
local Q, V3 = S and S.Quaternion, S and S.Vector3
-- 0.2.2: in the hand (the real weapon's root within 0.2 m of r_hand) the copy hangs on l_hand as before. Stowed (over
-- 0.3 m away: holstered, on the back) it is moved to the Helldiver's root and set where the real weapon is on the
-- body, mirrored across the body's x axis (position x flipped; rotation M R M, quaternion (x, -y, -z, w)).
local function qmirror(q)
    local x, y, z, w = S.Quaternion.to_elements(q)
    return S.Quaternion.from_elements(x, -y, -z, w)
end
local function relink(node, mode)
    local copy, me = MOUNT.units[1], MOUNT.me
    pcall(S.World.unlink_unit, MOUNT.w, copy)
    local ok, how = link(MOUNT.w, copy, me, node)
    MOUNT.mode = mode
    log(('[DWP] aim: the copy now hangs on %s (node %d): %s %s'):format(mode, node, tostring(ok), how))
end
-- 0.4.0, F7: in the hand, the copy either as 0.2.x has it (on l_hand, turned and set each frame) or linked plainly to
-- attach_hand_l (the rig's own left-hand attachment node, from the Hell Dead Redemption research) with no correction
local f7_was = false
local function plain_node(me) return try(S.Unit.has_node, me, 'attach_hand_l') and try(S.Unit.node, me, 'attach_hand_l') or nil end
local function aim()
    local down = bit.band(u32.dwp6_GetAsyncKeyState(0x76), 0x8000) ~= 0
    if down and not f7_was and MOUNT.units[1] then
        MOUNT.plain = not MOUNT.plain
        if MOUNT.plain and not plain_node(MOUNT.me) then MOUNT.plain = false; log('[DWP] F7: your Helldiver has no attach_hand_l node') end
        log('[DWP] F7: in the hand the copy is now ' .. (MOUNT.plain and 'linked plainly to attach_hand_l' or 'on l_hand, corrected each frame'))
        MOUNT.ptold = false
        if MOUNT.mode == 'hand' then MOUNT.mode = 'rehand' end
    end
    f7_was = down
    local copy, me, gun = MOUNT.units[1], MOUNT.me, MOUNT.gun
    if not (copy and me and gun and MOUNT.rhand) then return end
    if try(S.Unit.alive, gun) ~= true or try(S.Unit.alive, copy) ~= true then return end
    local ok, err = pcall(function()
        local gq, gp = S.Unit.world_rotation(gun, RI), S.Unit.world_position(gun, RI)
        local rp = S.Unit.world_position(me, MOUNT.rhand)
        local away = S.Vector3.length(gp - rp)
        MOUNT.mode = MOUNT.mode or 'hand'
        local hand_node = MOUNT.plain and plain_node(me) or MOUNT.hand
        if MOUNT.mode ~= 'the body' and away > 0.3 then relink(RI, 'the body')
        elseif (MOUNT.mode == 'the body' and away < 0.2) or MOUNT.mode == 'rehand' then
            relink(hand_node, 'hand')
            if MOUNT.plain then
                S.Unit.set_local_rotation(copy, RI, Q.identity())
                S.Unit.set_local_position(copy, RI, V3(0, 0, 0))
            end
        end
        if MOUNT.mode == 'hand' and MOUNT.plain then
            if not MOUNT.ptold then MOUNT.ptold = true; log(('[DWP] plain: copy root %s, attach_hand_l %s'):format(fmt(vec(S.Unit.world_position(copy, RI))), fmt(vec(S.Unit.world_position(me, plain_node(me)))))) end
        elseif MOUNT.mode == 'hand' then
            local hq, hp = S.Unit.world_rotation(me, MOUNT.hand), S.Unit.world_position(me, MOUNT.hand)
            local o = Q.rotate(Q.inverse(gq), gp - rp)
            local ox, oy, oz = V3.to_elements(o)
            local want = hp + Q.rotate(gq, V3(-ox, oy, oz))
            local hiq = Q.inverse(hq)
            S.Unit.set_local_rotation(copy, RI, Q.multiply(hiq, gq))
            S.Unit.set_local_position(copy, RI, Q.rotate(hiq, want - hp))
            if not MOUNT.told then MOUNT.told = true; log(('[DWP] aim: grip offset in the weapon frame %s'):format(fmt(ox, oy, oz))) end
            local st = state and state.fn()
            if st and MOUNT.muzzle and try(S.Unit.alive, MOUNT.muzzle) == true then
                local mp, mq = S.Unit.world_position(MOUNT.muzzle, MOUNT.mnode), S.Unit.world_rotation(MOUNT.muzzle, MOUNT.mnode)
                local px, py, pz = V3.to_elements(mp)
                local dx, dy, dz = V3.to_elements(Q.forward(mq))
                st.muzzle_pos[0], st.muzzle_pos[1], st.muzzle_pos[2] = px, py, pz
                st.muzzle_dir[0], st.muzzle_dir[1], st.muzzle_dir[2] = dx, dy, dz
                st.muzzle_ok = 1
                st.muzzle_seq = st.muzzle_seq + 1
                if not MOUNT.mtold then
                    MOUNT.mtold = true
                    local rq = MOUNT.rmuzzle and try(S.Unit.world_rotation, MOUNT.rmuzzle, try(S.Unit.node, MOUNT.rmuzzle, 'muzzle'))
                    local rx, ry, rz = vec(rq and Q.forward(rq))
                    log(('[DWP] fire: left muzzle at %s pointing %s; the right muzzle points %s'):format(fmt(px, py, pz), fmt(dx, dy, dz), fmt(rx, ry, rz)))
                end
            end
        else
            local st = state and state.fn()
            if st then st.muzzle_ok = 0 end
            local bq, bp = S.Unit.world_rotation(me, RI), S.Unit.world_position(me, RI)
            local biq = Q.inverse(bq)
            local lx, ly, lz = V3.to_elements(Q.rotate(biq, gp - bp))
            S.Unit.set_local_position(copy, RI, V3(-lx, ly, lz))
            S.Unit.set_local_rotation(copy, RI, qmirror(Q.multiply(biq, gq)))
            if not MOUNT.btold then MOUNT.btold = true; log(('[DWP] aim: stowed at %s on the body (the copy at x %.2f)'):format(fmt(lx, ly, lz), -lx)) end
        end
    end)
    if not ok and not MOUNT.failed then MOUNT.failed = true; log('[DWP] aim failed: ' .. tostring(err)) end
end

-- 0.6.0: the real second Liberator (F10, the DLL spawns it and wields it into slot 1). Its scene unit is found by its
-- id (a unit handle is the id times four), the copy is removed, and the real one is linked to attach_hand_l.
local function real_gun(st)
    local id = tonumber(st.second_unit)
    if id == REAL.id or id == 0 then return end
    if REAL.retry and REAL.clock < REAL.retry then return end
    REAL.retry = REAL.clock + 1
    if REAL.tried_id ~= id then REAL.tried_id, REAL.tries = id, 0 end
    REAL.tries = REAL.tries + 1
    if REAL.tries > 10 then return end
    REAL.unit = nil
    unmount('the real second Liberator replaces it')
    local w = try(S.Application.main_world)
    local units = w and try(S.World.units, w)
    if type(units) ~= 'table' then log('[DWP] real: no unit list') return end
    for _, u in ipairs(units) do
        local okc, h = pcall(ffi.cast, 'uintptr_t', u)
        if okc and math.floor(tonumber(h) / 4) == id then REAL.unit = u break end
    end
    if not REAL.unit then log(('[DWP] real: its unit %08X is not in the world'):format(id)) return end
    local me = MOUNT.me
    log(('[DWP] real: second Liberator %s, root %s; your Helldiver %s'):format(tostring(REAL.unit),
        fmt(vec(try(S.Unit.world_position, REAL.unit, RI))), tostring(me)))
    REAL.w = w
    me = me or REAL.me
    local node = me and plain_node(me)
    if node then
        pcall(S.World.unlink_unit, w, REAL.unit)
        local ok, how = link(w, REAL.unit, me, node)
        pcall(S.Unit.set_local_rotation, REAL.unit, RI, Q.identity())
        pcall(S.Unit.set_local_position, REAL.unit, RI, V3(0, 0, 0))
        log(('[DWP] real: linked to attach_hand_l (%d): %s %s'):format(node, tostring(ok), how))
        if ok then REAL.id = id end
    else
        log('[DWP] real: your Helldiver is not known to the addon (no copy was mounted): left where the game put it')
    end
end
local function real_watch(t)
    if not REAL.unit or REAL.told >= 3 then return end
    if t < (REAL.next or 0) then return end
    REAL.next = t + 10
    REAL.told = REAL.told + 1
    local me = MOUNT.me or REAL.me
    log(('[DWP] real: root %s, attach_hand_l %s'):format(fmt(vec(try(S.Unit.world_position, REAL.unit, RI))),
        me and fmt(vec(try(S.Unit.world_position, me, plain_node(me) or RI))) or '?'))
end

local overlay = hd2.ui.overlay({id = 'dwp', owner = OWNER})
local t, done45, done15, was = 0, false, false, false
overlay:draw(function(d, dt)
    dt = tonumber(dt) or 0
    if not find(dt) then return end
    local s = state.fn()
    local now = s.in_mission ~= 0
    if now and not was then t, done15, done45 = 0, false, false end
    was = now
    if not now then unmount('mission over'); s.muzzle_ok = 0 return end
    if MOUNT.me and try(S.Unit.alive, MOUNT.me) ~= true then unmount('the Helldiver is gone') end
    t = t + dt
    if MOUNT.units[1] then aim() end
    REAL.clock = t
    local okr, err = pcall(real_gun, s)
    if not okr and REAL.told < 3 then REAL.told = REAL.told + 1; log('[DWP] real failed: ' .. tostring(err)) end
    pcall(real_watch, t)
    if t >= 15 and not done15 then
        done15 = true
        local okp, w, me, gun, kids = pcall(probe, 'first look')
        if not okp then log('[DWP] probe failed: ' .. tostring(w)) else
            local okm, err = pcall(mount, w, me, gun, kids or {})
            if not okm then log('[DWP] mount failed: ' .. tostring(err)) end
        end
    end
    if t >= 45 and not done45 then
        done45 = true
        if MOUNT.units[1] then log(('[DWP] 30 s on: copy root %s, l_hand %s'):format(fmt(vec(try(S.Unit.world_position, MOUNT.units[1], RI))),
            fmt(vec(try(S.Unit.world_position, MOUNT.me, try(S.Unit.node, MOUNT.me, 'l_hand') or RI))))) end
    end
end)
log('[DWP] ready (waiting for dual_wield_probe.dll and a mission)')
