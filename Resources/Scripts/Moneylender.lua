--- Stage 2c: the moneylender. He takes the place of the bank, and his assassin is the only way to lose the game.
--- The week-end steps of an unpaid loan (reminder, collector) are messages; these two are the ones the player has to see.

--- The third week without a payment: the last warning, with what is owed and the ways out.
function LastChance()
    local owed = wm.DebtOwed()
    Dialog("A well-dressed man waits in your office. \"My employer, the moneylender, sends his regards. You owe him " ..
            owed .. " gold, and you have not paid for three weeks.\"")
    Dialog("\"He is a patient man, but his patience ends with this week. Pay him, or give him slaves or an empty " ..
            "building at his house in town: he takes slaves for seven tenths of their price and a building for half " ..
            "of it. If you do neither, someone else will come next week, and you will not see him.\"")
    local gold = wm.GetPlayerGold()
    if gold > 0 then
        local pay = math.min(gold, owed)
        local choice = ChoiceBox("", "\"Here, take " .. pay .. " gold now.\"", "\"Tell him he will have it.\"")
        if choice == 0 then
            local paid = wm.RepayDebt(pay)
            if wm.DebtOwed() == 0 then
                Dialog("He counts the " .. paid .. " gold twice. \"My employer will be pleased. Your debt is paid.\"")
            else
                Dialog("He counts the " .. paid .. " gold twice. \"That is a start. " .. wm.DebtOwed() ..
                        " gold are still missing, and the week has not got any longer.\"")
            end
            return
        end
    else
        ChoiceBox("", "\"Tell him he will have it.\"", "\"Get out of my house.\"")
    end
    Dialog("He smiles without his eyes. \"I am sure he will. Good day.\"")
end

--- The fourth week without a payment: the end of the game.
function Assassin()
    Dialog("Late at night, on the way home, a stranger asks you for a light. You never see the knife. " ..
            "The moneylender always collects, one way or another.")
    wm.GameOver()
end
