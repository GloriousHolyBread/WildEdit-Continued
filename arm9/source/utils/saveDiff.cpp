/*
*   This file is part of WildEdit
*   Copyright (C) 2020-2021 Universal-Team
*
*   This program is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   This program is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with this program.  If not, see <http://www.gnu.org/licenses/>.
*
*   Additional Terms 7.b and 7.c of GPLv3 apply to this file:
*       * Requiring preservation of specified reasonable legal notices or
*         author attributions in that material or in the Appropriate Legal
*         Notices displayed by works containing it.
*       * Prohibiting misrepresentation of the origin of that material,
*         or requiring that modified versions of such material be marked in
*         reasonable ways as different from the original version.
*/

#include "lang.hpp"
#include "saveDiff.hpp"
#include "saveUtils.hpp"
#include "stringUtils.hpp"

#include <cstring>

#define MAX_TILES_LISTED 20

extern std::vector<std::string> g_faceType, g_hairColor, g_hairStyle, TanLevel;

/* Make an independent copy of a save, so it can be changed freely. */
static std::unique_ptr<Sav> cloneSave(const u8 *data, u32 size) {
	std::shared_ptr<u8[]> copy(new u8[size]);
	memcpy(copy.get(), data, size);
	return SaveUtils::getSave(copy, size);
}

/* Get the text for a value, or the number if there is no text for it. */
static std::string textOf(const std::vector<std::string> &names, u8 value) {
	return value < names.size() ? names[value] : std::to_string(value);
}

static std::string change(const std::string &label, const std::string &before, const std::string &after) {
	return label + ": " + before + " -> " + after;
}

/*
	All functions below work the same way: "old" is a scratch copy of the loaded save.
	Each difference gets a line and is then applied to "old", so whatever still differs
	at the end is something that was not listed.
*/
static void diffPlayer(Player &old, const Player &now, std::vector<std::string> &lines) {
	const std::string who = StringUtils::UTF16toUTF8(now.name()) + ": ";
	const std::vector<std::string> genders = { Lang::get("MALE"), Lang::get("FEMALE") };

	if (old.name() != now.name()) {
		lines.push_back(who + change(Lang::get("PLAYER_NAME"), StringUtils::UTF16toUTF8(old.name()), StringUtils::UTF16toUTF8(now.name())));
		old.name(now.name());
	}

	if (old.wallet() != now.wallet()) {
		lines.push_back(who + change(Lang::get("PLAYER_WALLET"), std::to_string(old.wallet()), std::to_string(now.wallet())));
		old.wallet(now.wallet());
	}

	if (old.bank() != now.bank()) {
		lines.push_back(who + change(Lang::get("PLAYER_BANK"), std::to_string(old.bank()), std::to_string(now.bank())));
		old.bank(now.bank());
	}

	if (old.gender() != now.gender()) {
		lines.push_back(who + change(Lang::get("PLAYER_GENDER"), textOf(genders, old.gender()), textOf(genders, now.gender())));
		old.gender(now.gender());
	}

	if (old.tan() != now.tan()) {
		lines.push_back(who + change(Lang::get("PLAYER_TAN_VALUE"), textOf(TanLevel, old.tan()), textOf(TanLevel, now.tan())));
		old.tan(now.tan());
	}

	if (old.face() != now.face()) {
		lines.push_back(who + change(Lang::get("PLAYER_FACE"), textOf(g_faceType, old.face()), textOf(g_faceType, now.face())));
		old.face(now.face());
	}

	if (old.hairstyle() != now.hairstyle()) {
		lines.push_back(who + change(Lang::get("PLAYER_HAIRSTYLE"), textOf(g_hairStyle, old.hairstyle()), textOf(g_hairStyle, now.hairstyle())));
		old.hairstyle(now.hairstyle());
	}

	if (old.haircolor() != now.haircolor()) {
		lines.push_back(who + change(Lang::get("PLAYER_HAIRCOLOR"), textOf(g_hairColor, old.haircolor()), textOf(g_hairColor, now.haircolor())));
		old.haircolor(now.haircolor());
	}

	for (u8 i = 0; i < 15; i++) {
		std::unique_ptr<Item> oldItem = old.pocket(i), nowItem = now.pocket(i);

		if (oldItem->id() != nowItem->id()) {
			lines.push_back(who + change(Lang::get("POCKET") + " " + std::to_string(i + 1), oldItem->name(), nowItem->name()));
			oldItem->id(nowItem->id());
		}
	}

	int dresserItems = 0;
	for (u8 i = 0; i < 90; i++) {
		std::unique_ptr<Item> oldItem = old.dresser(i), nowItem = now.dresser(i);

		if (oldItem->id() != nowItem->id()) {
			oldItem->id(nowItem->id());
			dresserItems++;
		}
	}

	if (dresserItems > 0) lines.push_back(who + Lang::get("DRESSER") + ": " + std::to_string(dresserItems) + " " + Lang::get("DIFF_CHANGED"));
}

static void diffTown(Town &old, const Town &now, std::vector<std::string> &lines) {
	for (u8 i = 0; i < 36; i++) {
		std::unique_ptr<Acre> oldAcre = old.acre(i), nowAcre = now.acre(i);

		if (oldAcre->id() != nowAcre->id()) {
			lines.push_back(change(Lang::get("DIFF_ACRE") + " " + std::to_string(i + 1), std::to_string(oldAcre->id()), std::to_string(nowAcre->id())));
			oldAcre->id(nowAcre->id());
		}
	}

	std::vector<std::string> tiles;
	int tileAmount = 0;

	for (u16 i = 0; i < 4096; i++) {
		std::unique_ptr<Item> oldItem = old.item(i), nowItem = now.item(i);
		const bool buried = now.itemBuried(i);
		if (oldItem->id() == nowItem->id() && old.itemBuried(i) == buried) continue;

		if (tileAmount++ < MAX_TILES_LISTED) {
			/* 4x4 acres of 16x16 tiles, same position as shown in the Town Map Editor. */
			const int acre = i / 256, x = (acre % 4) * 16 + i % 16, y = (acre / 4) * 16 + (i % 256) / 16;
			tiles.push_back(change("  " + std::to_string(x) + " | " + std::to_string(y), oldItem->name(), nowItem->name()));
		}

		oldItem->id(nowItem->id());
		old.itemBuried(i, buried);
	}

	if (tileAmount > 0) {
		lines.push_back(Lang::get("DIFF_TOWN_MAP") + ": " + std::to_string(tileAmount) + " " + Lang::get("DIFF_CHANGED"));
		lines.insert(lines.end(), tiles.begin(), tiles.end());
		if (tileAmount > MAX_TILES_LISTED) lines.push_back("  ... +" + std::to_string(tileAmount - MAX_TILES_LISTED));
	}
}

/* Report everything that was not listed above. */
static void diffOther(const Sav &old, const Sav &now, std::vector<std::string> &lines) {
	/* Size of one save copy: EUR, USA, JPN, KOR. The checksum is 4 bytes before its end. */
	static constexpr u32 copySizes[4] = { 0x15FE0, 0x15FE0, 0x12224, 0x173FC };
	const u32 copySize = copySizes[(u8)now.getRegion()], checksum = copySize - 4;

	u32 amount = 0, first = 0;
	for (u32 i = 0; i < now.getLength(); i++) {
		/* The checksum and the second copy are always rewritten when saving. */
		if (i == checksum || i == checksum + 1 || (i >= copySize && i < copySize * 2)) continue;

		if (old.savePointer()[i] != now.savePointer()[i]) {
			if (amount++ == 0) first = i;
		}
	}

	if (amount > 0) {
		char text[64];
		snprintf(text, sizeof(text), "%lu bytes, first at 0x%05lX", (unsigned long)amount, (unsigned long)first);
		lines.push_back(Lang::get("DIFF_OTHER") + ": " + text);
	}
}

std::vector<std::string> SaveDiff::list(const u8 *before, const Sav &after) {
	std::vector<std::string> lines;
	std::unique_ptr<Sav> old = cloneSave(before, after.getLength());
	std::unique_ptr<Sav> now = cloneSave(after.savePointer(), after.getLength());

	if (!old || !now) {
		lines.push_back(Lang::get("DIFF_FAILED"));
		return lines;
	}

	for (u8 i = 0; i < 4; i++) {
		if (old->player(i)->exist() && now->player(i)->exist()) diffPlayer(*old->player(i), *now->player(i), lines);
	}

	diffTown(*old->town(), *now->town(), lines);
	diffOther(*old, *now, lines);
	return lines;
}
