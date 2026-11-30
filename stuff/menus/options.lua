-- optech2: the options page's script (options.menu): the language choice,
-- from the translations the game data has (localization/loc_<language>.txt).
function languages()
	local found = menu.languages()

	if #found < 2 then
		return {} -- nothing to choose between (the classic data has none)
	end

	local options = {}

	for _, language in ipairs(found) do
		options[#options + 1] = language.display .. "=" .. language.name
	end

	return {
		{
			type = "choice",
			label = "language",
			cvar = "language",
			options = table.concat(options, ";"),
			command = "menu_language",
			status = "the language of the game's text: messages, objectives, menus that have translations",
		},
	}
end
