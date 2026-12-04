-- optech2: the video page (video.menu). The settings that restart the video are
-- copied into ui_v_* cvars when the page opens and written back by apply().
local PENDING = {
	-- ui_v_ cvar, the real one; restart: changing it needs vid_restart
	{ "ui_v_renderer", "vid_renderer", restart = true },
	{ "ui_v_mode", "r_mode", restart = true },
	{ "ui_v_fullscreen", "vid_fullscreen", restart = true },
	{ "ui_v_vsync", "r_vsync", restart = true },
	{ "ui_v_anisotropic", "r_anisotropic", restart = true },
	{ "ui_v_msaa", "r_msaa_samples", restart = true },
	{ "ui_v_framegen", "r_framegen", restart = true }, -- optech2: AMD's swapchain is picked at start
}

local SCALES = { "r_hudscale", "r_consolescale", "r_menuscale", "crosshair_scale" }

local function renderer_family()
	local renderer = menu.cvar("vid_renderer")

	if renderer == "gles1" then return "gl1" end
	if renderer == "gles3" then return "gl3" end
	return renderer
end

-- optech2: the ui scale shown: one number for all four, else "custom"
local function current_uiscale()
	local hud = menu.value("r_hudscale")

	for _, name in ipairs(SCALES) do
		if menu.value(name) ~= hud then
			return "custom"
		end
	end

	if hud < 0 then
		return "-1"
	end

	if hud >= 1 and hud <= 6 and hud == math.floor(hud) then
		return tostring(math.floor(hud))
	end

	return "custom"
end

-- optech2: the nearest power of two at most the value, as the stock list shows it (0 = off)
local function power_of_two(value)
	local shown = 0

	for _, step in ipairs({ 2, 4, 8, 16 }) do
		if value >= step then
			shown = step
		end
	end

	return shown
end

-- optech2: the quality presets. Values for ui_v_* cvars are pending (applied by
-- apply); the rest change at once. filter: the texture filter (see filter_mode).
PRESETS = {
	{ "low", { r_renderscale = 0.75, r_upscaler = 1, r_sharpen = 0.25, ui_v_msaa = 0, ui_v_anisotropic = 0,
		r_bloom = 0, r_celshading = 0, r_smaa = 1, r_taa = 0 }, filter = "trilinear" },
	{ "medium", { r_renderscale = 1, r_upscaler = 1, r_sharpen = 0, ui_v_msaa = 0, ui_v_anisotropic = 4,
		r_bloom = 0, r_celshading = 0, r_smaa = 1, r_taa = 0 }, filter = "trilinear" },
	{ "high", { r_renderscale = 1, r_upscaler = 1, r_sharpen = 0, ui_v_msaa = 4, ui_v_anisotropic = 16,
		r_bloom = 0, r_celshading = 0, r_smaa = 1, r_taa = 0 }, filter = "trilinear" },
	{ "ultra", { r_renderscale = 1, r_upscaler = 1, r_sharpen = 0.2, ui_v_msaa = 8, ui_v_anisotropic = 16,
		r_bloom = 1, r_celshading = 0, r_smaa = 1, r_taa = 0 }, filter = "trilinear" },
	-- AMD FSR 3 (Vulkan): the view drawn at 2/3 size and rebuilt to full by FSR 3, which anti-aliases
	-- too (SMAA rests under it); OpenGL 3 has no FSR 3 and takes FSR 1 with SMAA instead
	{ "fsr3", { r_renderscale = 0.67, r_upscaler = 2, r_sharpen = 0.2, ui_v_msaa = 0, ui_v_anisotropic = 16,
		r_bloom = 1, r_celshading = 0, r_smaa = 1, r_taa = 0 }, filter = "trilinear" },
	-- the original look (big square texture pixels, no smoothing) at today's speed
	{ "classic", { r_renderscale = 1, r_upscaler = 0, r_sharpen = 0, ui_v_msaa = 0, ui_v_anisotropic = 0,
		r_bloom = 0, r_celshading = 0, r_smaa = 0, r_taa = 0 }, filter = "nearest" },
}

-- optech2: the texture filter cvar and its value for "nearest" / "trilinear" on this renderer
local function filter_mode(kind)
	if renderer_family() == "vk" then
		return "vk_texturemode", (kind == "nearest") and "VK_NEAREST" or "VK_MIPMAP_LINEAR"
	end

	return "gl_texturemode", (kind == "nearest") and "GL_NEAREST" or "GL_LINEAR_MIPMAP_LINEAR"
end

-- optech2: the preset the current settings match, else "custom"
local function current_preset()
	for _, preset in ipairs(PRESETS) do
		local same = true

		for name, value in pairs(preset[2]) do
			-- MSAA is held to what the GPU allows, so a smaller count still matches
			local max = menu.value("vid_msaa_max")
			local wanted = (name == "ui_v_msaa" and max >= 0 and value > max) and power_of_two(max) or value

			if math.abs(menu.value(name) - wanted) > 0.001 then
				same = false
			end
		end

		local filter_cvar, filter_value = filter_mode(preset.filter)

		if same and menu.cvar(filter_cvar) == filter_value then
			return preset[1]
		end
	end

	return "custom"
end

local function open_page(page)
	-- optech2: a switch between the video pages (or a preset) keeps the pending values
	if menu.value("ui_v_tabbing") == 1 then
		menu.set("ui_v_tabbing", 0)
	else
		for _, setting in ipairs(PENDING) do
			menu.set(setting[1], menu.cvar(setting[2]))
		end

		menu.set("ui_v_uiscale", current_uiscale())
		menu.set("ui_v_anisotropic", power_of_two(menu.value("r_anisotropic")))
		menu.set("ui_v_msaa", power_of_two(menu.value("r_msaa_samples")))
		menu.set("ui_v_vsync", menu.value("r_vsync")) -- optech2: off, on, adaptive, mailbox
	end

	menu.set("ui_v_tab", page)

	menu.set("ui_v_preset", current_preset())
	gl1_before = { menu.cvar("gl1_intensity"), menu.cvar("gl1_minlight") }
end

-- optech2: each page's "open" names its own, so "page" shows the right tab
function on_open() open_page("video") end
function open_quality() open_page("video_quality") end
function open_upscaling() open_page("video_upscaling") end
function open_performance() open_page("video_performance") end
function open_advanced() open_page("video_advanced") end

-- optech2: left and right on "page": the other tab replaces this one
function switch_tab()
	menu.set("ui_v_tabbing", 1)
	menu.command("menu_back")
	menu.command("menu " .. menu.cvar("ui_v_tab"))
	-- the classic look's page row is the second: stay on it, so right again goes on;
	-- the re-release look switches from its top bar's tabs, and starts at the top
	menu.command("menu_cursor " .. (menu.condition("styled") and 0 or 1))
end

-- optech2: a preset sets its values (the pending ones wait for apply)
function apply_preset()
	local chosen = menu.cvar("ui_v_preset")

	for _, preset in ipairs(PRESETS) do
		if preset[1] == chosen then
			for name, value in pairs(preset[2]) do
				local max = menu.value("vid_msaa_max")

				if name == "ui_v_msaa" and max >= 0 and value > max then
					value = power_of_two(max)
				end

				menu.set(name, value)
			end

			local filter_cvar, filter_value = filter_mode(preset.filter)
			menu.set(filter_cvar, filter_value)
			menu.set("ui_v_tabbing", 1)
			menu.command("menu_reload")
		end
	end
end

-- optech2: "reset to default": the pending values back to the current settings
function reset()
	menu.set("ui_v_tabbing", 0)
	menu.command("menu_reload")
end

-- optech2: conditions for the disabled items
function native_scale()
	return menu.value("r_renderscale") >= 1
end

function not_vulkan()
	return renderer_family() ~= "vk"
end

-- optech2: TAA runs on Vulkan (it needs the motion vectors), with or without MSAA,
-- on a GPU the renderer found able to (r_taa_available)
function taa_unavailable()
	return renderer_family() ~= "vk" or menu.value("r_taa_available") < 1 or menu.value("r_upscaler") >= 2
end

function taa_on()
	return menu.value("r_taa") > 0 and not taa_unavailable()
end

-- optech2: FSR 3 (r_upscaler 2) runs on Vulkan only; it anti-aliases too
function fsr3_on()
	return renderer_family() == "vk" and menu.value("r_upscaler") >= 2
end

-- optech2: FSR 3 frame generation needs Vulkan, two spare GPU queues
-- (r_framegen_available) and the FSR 3 upscaler, whose work it reuses
function framegen_unavailable()
	return renderer_family() ~= "vk" or menu.value("r_framegen_available") < 1 or menu.value("r_upscaler") < 2
end

function temporal_aa_on()
	return taa_on() or fsr3_on()
end

function no_antilag()
	return renderer_family() ~= "vk"
end

function renderer()
	local options = {}

	for _, entry in ipairs(menu.renderers()) do
		options[#options + 1] = entry.name .. "=" .. entry.value
	end

	return { { type = "choice", label = "renderer", alttext = "$m_graphics_api", cvar = "ui_v_renderer",
		options = table.concat(options, ";") } }
end

local function slider(label, cvar, min, max, step, format, status)
	return { type = "slider", label = label, cvar = cvar, min = min, max = max, step = step or 0.1,
		format = format, status = status }
end

local function toggle(label, cvar, status)
	return { type = "toggle", label = label, cvar = cvar, status = status }
end

-- optech2: what each renderer has, as the stock menu
function renderer_settings()
	local family = renderer_family()

	if family == "gl3" or family == "gl4" then
		return {
			slider("color intensity", family .. "_intensity", 0.1, 5.0),
			slider("overbrights", family .. "_overbrightbits", 0.1, 5.0),
			toggle("color light", family .. "_colorlight"),
			toggle("bloom", "r_bloom"),
			toggle("dynamic light", "r_dynamic", "lights from shots and explosions"),
		}
	elseif family == "vk" then
		return {
			slider("color intensity", "vk_intensity", 0, 5, 1, "%.0f"),
			slider("overbrights", "vk_overbrightbits", 0.1, 5.0),
			toggle("dynamic light", "r_dynamic", "lights from shots and explosions"),
		}
	elseif family == "gl1" then
		return {
			slider("color intensity", "gl1_intensity", 1.0, 10.0, 0.1, nil, "applies after apply"),
			slider("overbrights", "gl1_overbrightbits", 0, 2, 1, "%.0f"),
			slider("min. light level", "gl1_minlight", 0, 32, 4, "%.0f", "applies after apply"),
			toggle("dynamic light", "r_dynamic", "lights from shots and explosions"),
		}
	end

	return {}
end

-- optech2: the sample counts the GPU gives (vid_msaa_max, from the renderer; -1 = not known)
function msaa()
	local max = menu.value("vid_msaa_max")
	local options = { "off=0" }

	for _, samples in ipairs({ 2, 4, 8, 16 }) do
		if max < 0 or samples <= max then
			options[#options + 1] = samples .. "x=" .. samples
		end
	end

	return { { type = "choice", label = "multisampling", cvar = "ui_v_msaa", options = table.concat(options, ";"),
		status = max > 0 and ("your GPU allows up to " .. math.floor(max) .. "x") or nil } }
end

function filter()
	local family = renderer_family()

	if family == "vk" then
		return { { type = "choice", label = "texture filter", cvar = "vk_texturemode",
			options = "pixelated=VK_NEAREST;linear=VK_LINEAR;standard=VK_MIPMAP_NEAREST;trilinear=VK_MIPMAP_LINEAR" } }
	elseif family == "gl1" or family == "gl3" then
		return { { type = "choice", label = "texture filter", cvar = "gl_texturemode",
			options = "pixelated=GL_NEAREST;linear=GL_LINEAR;standard=GL_LINEAR_MIPMAP_NEAREST;"
				.. "trilinear=GL_LINEAR_MIPMAP_LINEAR" } }
	elseif family == "soft" then
		return { { type = "choice", label = "texture filter", cvar = "sw_texture_filtering", options = "off=0;on=1" } }
	end

	return {}
end

function apply()
	local restart = false

	for _, setting in ipairs(PENDING) do
		local pending = menu.cvar(setting[1])

		if pending ~= "" and menu.value(setting[1]) ~= menu.value(setting[2]) or
			(setting[2] == "vid_renderer" and pending ~= menu.cvar("vid_renderer")) then
			menu.set(setting[2], pending)
			restart = restart or setting.restart
		end
	end

	-- optech2: a fullscreen window always takes the desktop's size
	if menu.value("vid_fullscreen") == 2 then
		menu.set("r_mode", -2)
	end

	local scale = menu.cvar("ui_v_uiscale")

	if scale ~= "custom" then
		for _, name in ipairs(SCALES) do
			menu.set(name, tonumber(scale))
		end
	end

	if renderer_family() == "gl1" and (gl1_before[1] ~= menu.cvar("gl1_intensity") or
		gl1_before[2] ~= menu.cvar("gl1_minlight")) then
		restart = true
	end

	if restart then
		menu.command("vid_restart")
	end

	menu.command("menu_close")
end
