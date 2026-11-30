-- optech2: the Achievements page (achievements.menu): earned ones first,
-- then the rest; a hidden one shows as ??? until it's earned. The status
-- line under the list tells what the selected one is for.
function achievements()
	local all = menu.achievements()
	local earned, rest = {}, {}

	for _, achievement in ipairs(all) do
		if achievement.unlocked then
			earned[#earned + 1] = {
				label = "\u{2713} " .. achievement.name,
				status = achievement.description .. "  (earned " .. achievement.date .. ")",
			}
		elseif achievement.hidden then
			rest[#rest + 1] = { label = "   ???", status = "A secret: keep playing.", disabled = true }
		else
			rest[#rest + 1] = { label = "   " .. achievement.name, status = achievement.description, disabled = true }
		end
	end

	local lines = { { type = "label", label = #earned .. " of " .. #all .. " earned" } }

	for _, line in ipairs(earned) do lines[#lines + 1] = line end
	for _, line in ipairs(rest) do lines[#lines + 1] = line end

	if #all == 0 then
		lines[#lines + 1] = { type = "label", label = "This game has no achievements." }
	end

	return lines
end
