--- Default handler for the "girl:bought" event. It is run once for each girl the player buys at the slave market,
--- after she has been sent to the building (or dungeon) the player chose.
--- It does nothing by default. A girl can override it in her own event mapping (the <Triggers> element
--- of her girl file), by adding <Event Name="girl:bought" Script="MyScript.lua" Function="MyFunction" />.
---@param girl wm.Girl the girl that was bought
function OnBought(girl)
end
