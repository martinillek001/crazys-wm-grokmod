#!/usr/bin/env python3
"""
Converts image buttons in screen XML files to buttons of the new interface.

An image button such as
    <Button Name="Next Week" Image="NextWeek" .../>
becomes
    <Button Name="Next Week" Label="Next Week" Icon="next-week" Style="primary" .../>

The label is drawn with the UI font, the icon comes from Resources/Themes/Default/KitIcons and the box from the UI kit
(Resources/Themes/Default/Kit). Attributes:
    Label         text of the button
    Icon          name of a kit icon, may be left out
    Style         primary, secondary (default), danger or ghost
    IconPosition  "right" puts the icon after the label

Buttons whose image is not in the table below are left as they are, and listed at the end. Building pictures (the
town map and the buttons that pick a building) stay images until their screens are redesigned.

Usage: convert_buttons.py <folder or file> ...
The files are changed in place. Running the script again changes nothing.
"""

import re
import sys
from pathlib import Path

# image -> (label, icon, style); the label is the text on the old image, with a few unclear ones made clearer
BUTTONS = {
    "AdCampaign":     ("Ad Campaign", "fame", "secondary"),
    "Asterisk":       ("", "info", "secondary"),
    "Back":           ("Back", "back", "secondary"),
    "Begin":          ("Begin", "walk", "secondary"),
    "Bribe":          ("Set Bribery Rate", "coins", "secondary"),
    "Building":       ("Building Setup", "manage", "secondary"),
    "BuildMoreRooms": ("Add 5 Rooms", "rooms", "secondary"),
    "Buy":            ("Buy", "buy", "secondary"),
    "Buy10":          ("Buy 10", "buy", "secondary"),
    "Buy20":          ("Buy 20", "buy", "secondary"),
    "BuySlave":       ("Buy Selected Slave", "buy", "primary"),
    "Cancel":         ("Cancel", "close", "secondary"),
    "Continue":       ("Continue", "chevron-right", "primary"),
    "ContinueBtn":    ("Continue", "chevron-right", "primary"),
    "CreateMovie":    ("Create Movie", "plus", "secondary"),
    "DayToggle":      ("Day", "day", "secondary"),
    "Delete":         ("Delete", "close", "danger"),
    "Deposit":        ("Deposit", "gold", "secondary"),
    "DepositAll":     ("Deposit All", "gold", "secondary"),
    "Dungeon":        ("Visit Dungeon", "dungeon", "secondary"),
    "Equip":          ("Equip/Use", "check", "secondary"),
    "Feed":           ("Allow Food", "food", "secondary"),
    "Fire":           ("Fire", "dismiss", "danger"),
    "FireGirl":       ("Fire Girl", "dismiss", "danger"),
    "ForceSlave":     ("Brand as Slave", "chain", "danger"),
    "FreeSlave":      ("Free Slave", "unlock", "secondary"),
    "Gallery":        ("View Gallery", "eye", "secondary"),
    "Girls":          ("Girl Management", "girls", "secondary"),
    "GiveGift":       ("Manage Inventory", "items", "secondary"),
    "GoTo":           ("Go To Selected", "chevron-right", "secondary"),
    "Hire":           ("Hire", "user-check", "secondary"),
    "Load":           ("Load", "load", "primary"),
    "LoadGame":       ("Load Game", "load", "secondary"),
    "MarketResearch": ("Market Research", "search", "secondary"),
    "Menu":           ("Menu", "menu", "secondary"),
    "minus_24x24":    ("", "minus", "secondary"),
    "NewGame":        ("New Game", "plus", "secondary"),
    "Next":           ("Next", "arrow-right", "secondary"),
    "NextWeek":       ("Next Week", "next-week", "primary"),
    "NightToggle":    ("Night", "night", "secondary"),
    "NoFeed":         ("Stop Feeding", "food", "secondary"),
    "Ok":             ("OK", "check", "primary"),
    "plus_24x24":     ("", "plus", "secondary"),
    "Prev":           ("Prev", "arrow-left", "secondary"),
    "Quit":           ("Quit", "exit", "danger"),
    "QuitGame":       ("Quit Game", "exit", "secondary"),
    "Release":        ("Release", "unlock", "secondary"),
    "ReleaseMovie":   ("Release Movie", "check", "primary"),
    "Revert":         ("Revert", "back", "secondary"),
    "Save":           ("Save Game", "save", "secondary"),
    "SelectAllCust":  ("Select All Customers", "check", "secondary"),
    "SelectAllGirls": ("Select All Girls", "check", "secondary"),
    "Sell10":         ("Sell 10", "sell", "secondary"),
    "SellAll":        ("Sell All", "sell", "secondary"),
    "SellSlave":      ("Sell Slave", "sell", "danger"),
    "SendDungeon":    ("Send to Dungeon", "dungeon", "danger"),
    "Settings":       ("Settings", "settings", "secondary"),
    "SettingsBtn":    ("Settings", "settings", "secondary"),
    "ShiftDown":      ("", "arrow-down", "secondary"),
    "ShiftLeft":      ("", "arrow-left", "secondary"),
    "ShiftRight":     ("", "arrow-right", "secondary"),
    "ShiftUp":        ("", "arrow-up", "secondary"),
    "ShowMore":       ("More Details", "more", "secondary"),
    "Staff":          ("Gang Management", "gangs", "secondary"),
    "Survey":         ("Survey", "list", "secondary"),
    "TakeGold":       ("Take Gold", "gold", "secondary"),
    "Talk":           ("Interact", "talk", "secondary"),
    "Torture":        ("Torture", "bolt", "danger"),
    "TransferGirls":  ("Transfer Girls", "transfer", "secondary"),
    "TurnSum":        ("Turn Summary", "list", "secondary"),
    "Unequip":        ("Unequip", "minus", "secondary"),
    "UpAds":          ("Weapons", "plus", "secondary"),
    "ViewDetails":    ("Girl Details", "eye", "secondary"),
    "VisitBuildings": ("Visit Buildings", "buildings", "secondary"),
    "VisitTown":      ("Visit Town", "town", "secondary"),
    "WalkAround":     ("Walk Around Town", "walk", "secondary"),
    "Withdraw":       ("Withdraw", "coins", "secondary"),
    "WithdrawAll":    ("Withdraw All", "coins", "secondary"),
    "YourOffice":     ("Your Office", "office", "secondary"),
}

# (image, button name) -> label, where one image was used for a different action
LABELS = {
    ("ShowMore", "Config"): "Game Rules",
}
ICONS = {
    ("ShowMore", "Config"): "settings",
}

# icons go after these labels
ICON_AFTER = {"Next", "Go To Selected", "Continue"}

# a <Button ...> tag; attribute values may contain ">" (e.g. PushWindow="<back>")
BUTTON_TAG = re.compile(r'<Button\b(?:[^>"]|"[^"]*")*/?>')
IMAGE_ATTR = re.compile(r'(\s)Image="([^"]*)"')
NAME_ATTR = re.compile(r'\sName="([^"]*)"')


def convert_tag(tag, unknown):
    image = IMAGE_ATTR.search(tag)
    if not image:
        return tag
    name_match = NAME_ATTR.search(tag)
    name = name_match.group(1) if name_match else ""
    image_name = image.group(2)
    if image_name not in BUTTONS:
        unknown.add(image_name)
        return tag
    label, icon, style = BUTTONS[image_name]
    label = LABELS.get((image_name, name), label)
    icon = ICONS.get((image_name, name), icon)
    parts = []
    if label:
        parts.append(f'Label="{label}"')
    if icon:
        parts.append(f'Icon="{icon}"')
    parts.append(f'Style="{style}"')
    if label in ICON_AFTER:
        parts.append('IconPosition="right"')
    return tag[:image.start()] + image.group(1) + " ".join(parts) + tag[image.end():]


def convert_file(path, unknown):
    text = path.read_text(encoding="utf-8")
    converted = BUTTON_TAG.sub(lambda m: convert_tag(m.group(0), unknown), text)
    if converted != text:
        path.write_text(converted, encoding="utf-8")
        return True
    return False


def main(args):
    if not args:
        print(__doc__)
        return 1
    files = []
    for arg in args:
        p = Path(arg)
        files.extend(sorted(p.glob("*.xml")) if p.is_dir() else [p])
    unknown = set()
    changed = [f for f in files if convert_file(f, unknown)]
    print(f"Converted buttons in {len(changed)} of {len(files)} files.")
    if unknown:
        print("Left as images:", ", ".join(sorted(unknown, key=str.lower)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
