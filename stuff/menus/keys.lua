-- optech2: the key binding pages (keys.menu and its tabs keys_weapon, keys_inventory,
-- keys_multiplayer): each page's "open" names its own tab, so "page" shows it
function open_player() menu.set("ui_k_tab", "keys") end
function open_weapon() menu.set("ui_k_tab", "keys_weapon") end
function open_inventory() menu.set("ui_k_tab", "keys_inventory") end
function open_multiplayer() menu.set("ui_k_tab", "keys_multiplayer") end
function open_game() menu.set("ui_k_tab", "keys_game") end -- a mod's page (menus/keys_game.menu)

-- optech2: the chosen tab replaces this page; the classic look stays on its "page" row
function switch_tab()
	menu.command("menu_back")
	menu.command("menu " .. menu.cvar("ui_k_tab"))
	menu.command("menu_cursor 0")
end
