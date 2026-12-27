-- Portals HUD (mods/yui/portals_hud): draws the Portals mod's portal frames where they stand in the world, with
-- HD2Runtime's screen overlay (hd2.ui.overlay). Portals is a HellForge code mod; this reads its portals through LuaJIT's
-- ffi (portals.dll exports portals_list and portals_view, version 1).
-- Parts adapted from Chef Shared Loader by Th3chef (github.com/Th3chef/Chef-Shared-Loader, src/loader.lua): finding the
-- view camera (a living unit with Unit.num_cameras > 0, its Unit.camera(u, 1)), projecting a world point with
-- Camera.world_to_screen (bottom-left origin) and the behind-the-camera check, with Th3chef's permission (as the Alva HUD).
local OWNER = 'mods/yui/portals_hud'

local sink, sink_tried
local function log(message)
    pcall(print, message)
    if not sink_tried then
        sink_tried = true
        local ok, result = pcall(function() return CowboyBingusModLoader.open_log('PortalsHUD.log') end)
        if ok then sink = result end
    end
    if sink then
        if not pcall(function() sink:write(message .. '\n'); if sink.flush then sink:flush() end end) then sink = nil end
    end
end

local ok, hd2 = pcall(require, 'mods/skyeshade/hd2runtime')
if not ok or type(hd2) ~= 'table' or type(hd2.ui) ~= 'table' or type(hd2.ui.overlay) ~= 'function' then
    log('[Portals HUD] HD2Runtime with hd2.ui.overlay is not available: no portals drawn (' .. tostring(hd2) .. ')')
    return
end

local ffi = require('ffi')
pcall(ffi.cdef, [[
typedef int (*porthud1_list)(unsigned int version, float *out, int max);
typedef int (*porthud1_view)(unsigned int version, float *out);
void *porthud1_GetModuleHandleA(const char *name) __asm__("GetModuleHandleA");
void *porthud1_GetProcAddress(void *module, const char *name) __asm__("GetProcAddress");
]])
local k32 = ffi.load('kernel32')

local WIDTH, HEIGHT = 2.0, 3.0               -- the frame (portals.c's WIDTH and HEIGHT)
local MAX = 64
local COLOURS = {{90, 170, 255}, {255, 150, 50}} -- odd portals blue, even ones orange

local DLL = {list = nil, view = nil, look = 0, buf = ffi.new('float[?]', MAX * 6), vbuf = ffi.new('float[6]'), told = false}
local t_now = 0
local function find()
    if DLL.list then return true end
    if t_now < DLL.look then return false end
    DLL.look = t_now + 2
    local module = k32.porthud1_GetModuleHandleA('portals.dll')
    if module == nil then return false end
    local l = k32.porthud1_GetProcAddress(module, 'portals_list')
    local v = k32.porthud1_GetProcAddress(module, 'portals_view')
    if l == nil or v == nil then
        if not DLL.told then DLL.told = true; log('[Portals HUD] portals.dll has no portals_list / portals_view: an older build?') end
        return false
    end
    DLL.list, DLL.view = ffi.cast('porthud1_list', l), ffi.cast('porthud1_view', v)
    log('[Portals HUD] found portals.dll')
    return true
end

-- ---- the view camera: the engine camera nearest the one portals.dll reads (Alva HUD 0.1.6c's search) ----------------
local CAM = {unit = nil, list = nil, i = 0, retry = 0, checked = 0, told = 0}
local function S() return rawget(_G, 'stingray') end
local function my_view()
    if DLL.view(1, DLL.vbuf) ~= 1 then return nil end
    return DLL.vbuf[0], DLL.vbuf[1], DLL.vbuf[2]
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
    local hx, hy, hz = my_view()
    if CAM.unit then
        local oka, alive = pcall(s.Unit.alive, CAM.unit)
        if oka and alive == true then
            if not hx or t < CAM.checked then return CAM.unit end
            CAM.checked = t + 1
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
        CAM.list, CAM.i, CAM.best, CAM.gap, CAM.seen = units, 0, nil, nil, 0
    end
    local last = math.min(#CAM.list, CAM.i + 500)
    for i = CAM.i + 1, last do
        local u = CAM.list[i]
        local oka, alive = pcall(s.Unit.alive, u)
        if oka and alive == true then
            local okn, n = pcall(s.Unit.num_cameras, u)
            if okn and type(n) == 'number' and n > 0 then
                CAM.seen = CAM.seen + 1
                if not hx then CAM.unit, CAM.list = u, nil; return u end
                local gap = cam_gap(s, u, hx, hy, hz)
                if gap and (not CAM.gap or gap < CAM.gap) then CAM.best, CAM.gap = u, gap end
            end
        end
    end
    CAM.i = last
    if last >= #CAM.list then
        local found = CAM.best and CAM.gap and CAM.gap < 4
        if CAM.told < 6 then
            CAM.told = CAM.told + 1
            log(('[Portals HUD] camera: %d cameras in the world, nearest to the view %s'):format(CAM.seen,
                CAM.gap and ('%.1f m away%s'):format(CAM.gap, found and ' (taken)' or ' (too far: none taken)') or 'none'))
        end
        CAM.list = nil
        if found then CAM.unit = CAM.best; CAM.checked = t + 1; return CAM.unit end
        CAM.retry = t + 2
    end
    return nil
end
local told_view = false
local function view(d)
    local s = S()
    if type(s) ~= 'table' or not (s.Unit and s.Camera and s.Vector3 and s.Quaternion and s.World and s.Application) then return nil end
    local u = cam_unit(s, t_now)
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
    if not told_view then told_view = true; log(('[Portals HUD] view: overlay %dx%d, screen %dx%d'):format(W, H, bw, bh)) end
    return {s = s, c = c, cx = cx, cy = cy, cz = cz, fx = fx, fy = fy, fz = fz, W = W, H = H, kx = W / bw, ky = H / bh}
end
-- a world point on the overlay (off screen allowed), or nil when behind the camera
local NEAR = 0.3
local function project(v, x, y, z)
    local ax, ay, az = x - v.cx, y - v.cy, z - v.cz
    if ax * v.fx + ay * v.fy + az * v.fz < NEAR * 0.99 then return nil end
    local sx, sy = v.s.Vector3.to_elements(v.s.Camera.world_to_screen(v.c, v.s.Vector3(x, y, z)))
    if type(sx) ~= 'number' then return nil end
    return sx * v.kx, v.H - sy * v.ky, math.sqrt(ax * ax + ay * ay + az * az)
end

-- ---- drawing ------------------------------------------------------------------------------------------------------
-- 0.1.7: an edge is cut, not dropped: at the camera's near plane in the world, then at the screen's edges (played: a
-- near portal seen from some angles lost the edges whose far corner was behind the camera or far off screen)
local function clip2d(x0, y0, x1, y1, xmin, ymin, xmax, ymax)
    local t0, t1, dx, dy = 0, 1, x1 - x0, y1 - y0
    local p = {-dx, dx, -dy, dy}
    local q = {x0 - xmin, xmax - x0, y0 - ymin, ymax - y0}
    for i = 1, 4 do
        if p[i] == 0 then
            if q[i] < 0 then return nil end
        else
            local t = q[i] / p[i]
            if p[i] < 0 then if t > t1 then return nil elseif t > t0 then t0 = t end
            else if t < t0 then return nil elseif t < t1 then t1 = t end end
        end
    end
    return x0 + dx * t0, y0 + dy * t0, x0 + dx * t1, y0 + dy * t1
end
-- 0.1.8: HD2Runtime's overlay draws at most 1024 items a frame and refuses the rest (docs/ui-overlay.md), and 0.1.7's
-- dotted lines spent hundreds per portal: with two or three portals in view the last ones drawn lost their edges. A line
-- is now a few boxes: as many as its slant needs (one box for a line along an axis), at most 24, from a frame budget.
local BUDGET = 900
local budget = BUDGET
local function line(d, v, x0, y0, x1, y1, thick, col)
    local h = thick / 2
    x0, y0, x1, y1 = clip2d(x0, y0, x1, y1, -h, -h, v.W + h, v.H + h)
    if not x0 then return end
    local dx, dy = x1 - x0, y1 - y0
    local n = math.max(1, math.min(24, math.ceil(math.min(math.abs(dx), math.abs(dy)) / math.max(thick, 1))))
    n = math.min(n, budget)
    if n < 1 then return end
    budget = budget - n
    for i = 0, n - 1 do
        local ax, ay = x0 + dx * i / n, y0 + dy * i / n
        local bx, by = x0 + dx * (i + 1) / n, y0 + dy * (i + 1) / n
        local lx, ty = math.min(ax, bx) - h, math.min(ay, by) - h
        d:rect(lx, ty, math.abs(bx - ax) + thick, math.abs(by - ay) + thick, col, 4)
    end
end
-- a world segment, cut where it passes behind the camera's near plane
local function seg(d, v, a, b, thick, col)
    local da = (a[1] - v.cx) * v.fx + (a[2] - v.cy) * v.fy + (a[3] - v.cz) * v.fz
    local db = (b[1] - v.cx) * v.fx + (b[2] - v.cy) * v.fy + (b[3] - v.cz) * v.fz
    if da < NEAR and db < NEAR then return end
    if da < NEAR or db < NEAR then
        local t = (NEAR - da) / (db - da)
        local m = {a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t, a[3] + (b[3] - a[3]) * t}
        if da < NEAR then a = m else b = m end
    end
    local x0, y0 = project(v, a[1], a[2], a[3])
    local x1, y1 = project(v, b[1], b[2], b[3])
    if x0 and x1 then line(d, v, x0, y0, x1, y1, thick, col) end
end
local function frame(d, v, c, n, inset, thick, col)
    local lx, ly = -n[2], n[1]                    -- along the frame's face
    local hw = WIDTH / 2 - inset
    local z0, z1 = c[3] + 0.05 + inset, c[3] + HEIGHT - inset
    local p = {{c[1] - lx * hw, c[2] - ly * hw, z0}, {c[1] + lx * hw, c[2] + ly * hw, z0},
               {c[1] + lx * hw, c[2] + ly * hw, z1}, {c[1] - lx * hw, c[2] - ly * hw, z1}}
    for i = 1, 4 do seg(d, v, p[i], p[i % 4 + 1], thick, col) end
end
local pulse = 0
local function draw_portals(d, v, count)
    local sc = d.scale or 1
    for i = 0, count - 1 do
        local o = i * 6
        local c = {DLL.buf[o], DLL.buf[o + 1], DLL.buf[o + 2]}
        local n = {DLL.buf[o + 3], DLL.buf[o + 4]}
        local num = math.floor(DLL.buf[o + 5] + 0.5) + 1
        local dist = math.sqrt((c[1] - v.cx) ^ 2 + (c[2] - v.cy) ^ 2 + (c[3] - v.cz) ^ 2)
        if dist < 250 then
            local rgb = COLOURS[(num - 1) % 2 + 1]
            local fade = dist < 120 and 1 or (250 - dist) / 130
            local glow = 0.75 + 0.25 * math.sin(pulse * 3 + num)
            local thick = math.max(1.5, math.min(8, 60 / math.max(dist, 1))) * sc
            frame(d, v, c, n, 0, thick, {rgb[1], rgb[2], rgb[3], math.floor(240 * fade)})
            frame(d, v, c, n, 0.12, thick * 0.6, {rgb[1], rgb[2], rgb[3], math.floor(150 * fade * glow)})
            -- a few faint bars across the face, drifting up: the portal's surface
            for k = 0, 3 do
                local h = ((pulse * 0.6 + k / 4) % 1) * (HEIGHT - 0.3) + 0.15
                local lx, ly = -n[2], n[1]
                local hw = WIDTH / 2 - 0.15
                seg(d, v, {c[1] - lx * hw, c[2] - ly * hw, c[3] + h}, {c[1] + lx * hw, c[2] + ly * hw, c[3] + h},
                    math.max(1, thick * 0.35), {rgb[1], rgb[2], rgb[3], math.floor(70 * fade)})
            end
            local tx, ty = project(v, c[1], c[2], c[3] + HEIGHT + 0.35)
            if tx and tx > 0 and tx < v.W and ty > 0 and ty < v.H then
                local nxt = num % count + 1
                d:text(count > 1 and ('%d \226\134\146 %d'):format(num, nxt) or tostring(num), tx, ty,
                    {size = math.max(12, math.min(26, 400 / math.max(dist, 1))) * sc, colour = {rgb[1], rgb[2], rgb[3], math.floor(230 * fade)}, z = 5, align = 'center'})
            end
        end
    end
end

local overlay = hd2.ui.overlay({id = 'portals', owner = OWNER})
local told_refused = false
local failed = false
overlay:draw(function(d, dt)
    dt = tonumber(dt) or 0
    t_now = t_now + dt
    pulse = pulse + dt
    if failed or not find() then return end
    local ok2, err = pcall(function()
        budget = BUDGET
        local count = DLL.list(1, DLL.buf, MAX)
        if count <= 0 then return end
        local v = view(d)
        if not v then return end
        draw_portals(d, v, count)
        if not told_refused and overlay.status then
            local okS, st = pcall(overlay.status, overlay)
            if okS and type(st) == 'table' and (st.refused or 0) > 0 then
                told_refused = true
                log(('[Portals HUD] the overlay refused %d items (first: %s)'):format(st.refused, tostring(st.first_refusal)))
            end
        end
    end)
    if not ok2 then failed = true; log('[Portals HUD] drawing failed, off: ' .. tostring(err)) end
end)

log('[Portals HUD] ready (waiting for Portals)')
