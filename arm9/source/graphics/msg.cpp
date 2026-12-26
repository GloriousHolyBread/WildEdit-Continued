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

#include "colors.hpp"
#include "coreUtils.hpp"
#include "gui.hpp"
#include "lang.hpp"
#include "msg.hpp"
#include <algorithm>

void Msg::DisplayWarnMsg(std::string Text) {
	/* Clearing Layer 2 first, so we can draw perfectly fine on this Layer. */
	drawSmooth([&] {
		Gui::clearScreen(true, true);
		Gui::clearScreen(false, true);
		drawRectangle(0, 70, 256, 60, DARKER_GRAY, true, true);
		printTextCentered(Text, 0, 80, true, true);
	});

	for (int i = 0; i < 60*2; i++) {
		swiWaitForVBlank();
	}

	/* Clear Layer 2 again. */
	Gui::DrawScreen();
}

/* Display a Message without waiting. It stays until something else is drawn. */
void Msg::DisplayMsg(std::string Text) {
	drawSmooth([&] {
		Gui::clearScreen(true, true);
		Gui::clearScreen(false, true);
		drawRectangle(0, 70, 256, 60, DARKER_GRAY, true, true);
		printTextCentered(Text, 0, 80, true, true);
	});
}

/* Display a Message, which can be skipped with A. */
void Msg::DisplayWaitMsg(std::string waitMsg) {
	/* Clearing Layer 2 first, so we can draw perfectly fine on this Layer. */
	drawSmooth([&] {
		Gui::clearScreen(true, true);
		Gui::clearScreen(false, true);
		drawRectangle(0, 70, 256, 60, DARKER_GRAY, true, true);
		printTextCentered(waitMsg, 0, 80, true, true);
		printTextCentered(Lang::get("A_CONTINUE"), 0, 175, true, true);
	});

	while(1) {
		scanKeys();

		if (keysDown() & KEY_A) break;
	}

	Gui::DrawScreen();
}

/* Display a prompt message. */
bool Msg::promptMsg(std::string promptMsg, const std::string &controls) {
	bool result = false, doAction = true;
	/* Clearing Layer 2 first, so we can draw perfectly fine on this Layer. */
	drawSmooth([&] {
		Gui::clearScreen(true, true);
		Gui::clearScreen(false, true);
		drawRectangle(0, 70, 256, 60, DARKER_GRAY, true, true);
		printTextCentered(promptMsg, 0, 80, true, true);
		printTextCentered(Lang::get(controls), 0, 175, true, true);
	});

	while(doAction) {
		scanKeys();
		if (keysDown() & KEY_A) {
			result = true;
			doAction = false;
		}

		if (keysDown() & KEY_B) {
			result = false;
			doAction = false;
		}
	}

	Gui::DrawScreen();
	return result;
}

#define LINES_PER_PAGE 9

/* Display a scrollable list as a prompt. A confirms, B cancels. */
bool Msg::promptList(const std::string &title, const std::vector<std::string> &lines) {
	const int maxScroll = std::max(0, (int)lines.size() - LINES_PER_PAGE);
	int scroll = 0;
	bool redraw = true, result = false;

	while(1) {
		if (redraw) {
			drawSmooth([&] {
				Gui::clearScreen(false, true);
				Gui::clearScreen(true, true);
				printTextCentered(title, 0, 2, true, true);

				for (int i = 0; i < LINES_PER_PAGE && scroll + i < (int)lines.size(); i++) {
					printTextMaxW(lines[scroll + i], 246, 1, 4, 24 + i * 16, true, true);
				}

				printTextCentered(Lang::get(maxScroll > 0 ? "LIST_SCROLL_CONFIRM" : "A_CONFIRM_B_CANCEL"), 0, 175, true, true);
			});
			redraw = false;
		}

		swiWaitForVBlank();
		scanKeys();
		const u32 pressed = keysDown(), held = keysDownRepeat();

		if (pressed & KEY_A) {
			result = true;
			break;
		}

		if (pressed & KEY_B) break;

		if ((held & KEY_DOWN) && scroll < maxScroll) {
			scroll++;
			redraw = true;

		} else if ((held & KEY_UP) && scroll > 0) {
			scroll--;
			redraw = true;
		}
	}

	Gui::DrawScreen();
	return result;
}

/* Returns true if editing is allowed, otherwise tells the user how to enable it. */
bool Msg::checkEditing() {
	if (CoreUtils::canEdit()) return true;

	oamDisable(&oamMain); // Sprites would cover the message.
	Msg::DisplayWaitMsg(Lang::get("READ_ONLY_HINT"));
	oamEnable(&oamMain);
	return false;
}

void Msg::notImplemented() { Msg::DisplayWarnMsg(Lang::get("NOT_IMPLEMENTED_YET")); };