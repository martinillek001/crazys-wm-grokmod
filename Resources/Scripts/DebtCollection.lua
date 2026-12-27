--- Stage R2: a customer took one of your girls without the money to pay for her and signed a note for the rest. The
--- note is past due and he has not paid. The other overdue notes of the week went to the moneylender; this one, the
--- biggest, is for the player to decide: the debtor waits in his house (see Audience.h).
function Overdue()
    local who = wm.CustomerDebtWho()
    if who == "" then return end
    local amount = wm.CustomerDebtAmount()
    Dialog("Your bookkeeper brings in " .. who .. " and lays his note on your desk. He owes you " .. amount ..
            " gold for a night in your brothel. It was due a week ago and he has not paid a copper." .. wm.AudienceNote())
    local options = { "Sell the note to the moneylender (" .. wm.AudienceSale(math.ceil(amount / 2)) .. " gold now)" }
    local actions = { 0 }
    if wm.CustomerDebtCanCollect() == 1 then
        table.insert(options, "Send a gang to collect it (half the time they find the gold; the guard notices)")
        table.insert(actions, 1)
    end
    if wm.CustomerDebtCanTakeDaughter() == 1 then
        table.insert(options, "Take his daughter as a debt slave (she gets papers; the guard notices)")
        table.insert(actions, 2)
    end
    table.insert(options, "Forgive him the debt")
    table.insert(actions, 3)
    table.insert(options, "Let me think about it")
    local choice = ChoiceBox("", table.unpack(options))
    if choice == #options - 1 then
        wm.ThinkAboutIt()
        return
    end
    Dialog(wm.CustomerDebtResolve(actions[choice + 1]))
end
