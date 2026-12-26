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

#include "fruitCalculator.hpp"

extern bool touching(touchPosition touch, Structs::ButtonPos button);

static const char *const fruitNames[FruitTrees::FruitAmount] = {
	"FRUIT_APPLE", "FRUIT_ORANGE", "FRUIT_PEAR", "FRUIT_PEACH", "FRUIT_CHERRY", "FRUIT_COCONUT"
};

static const char *const stageNames[FruitTrees::StageAmount] = {
	"TREE_SAPLING", "TREE_SMALL", "TREE_MEDIUM", "TREE_LARGE",
	"TREE_WITH_FRUIT", "TREE_REGROWING_1", "TREE_REGROWING_2", "TREE_REGROWING_3"
};

/* The results on the top screen. */
void FruitCalculator::DrawReport(void) const {
	const FruitTrees::Report &report = this->report;
	const std::string bells = " " + Lang::get("BELLS");

	printTextCentered(Lang::get("FRUIT_CALCULATOR_TITLE"), 0, 2, true, true);
	printText(Lang::get("FRUIT_TREES_COUNTED") + std::to_string(report.trees), 10, 24, true, true);

	/* Young trees on the left, fully grown ones on the right. */
	for (int i = 0; i < FruitTrees::StageAmount; i++) {
		printTextMaxW(Lang::get(stageNames[i]) + ": " + std::to_string(report.stages[i]), 116, 1, i < 4 ? 10 : 130, 44 + (i % 4) * 16, true, true);
	}

	printTextMaxW(Lang::get("FRUIT_READY") + std::to_string(report.readyFruits) + " = " + std::to_string(report.readyBells) + bells, 236, 1, 10, 114, true, true);
	printTextMaxW(Lang::get("FRUIT_PER_DAY") + std::to_string(report.bellsPerDay) + bells, 236, 1, 10, 132, true, true);
	printTextMaxW(Lang::get("FRUIT_PER_DAY_GROWN") + std::to_string(report.bellsPerDayGrown) + bells, 236, 1, 10, 150, true, true);
	printTextCenteredMaxW(Lang::get(this->changed ? "FRUIT_CHANGED" : "FRUIT_ESTIMATE"), 250, 1, 0, 174, true, true);
}

/* The fruit selection on the bottom screen. */
void FruitCalculator::DrawFruits(void) const {
	printTextCenteredMaxW(Lang::get(this->settings.native == -1 ? "FRUIT_SET_NATIVE" : "FRUIT_SELECT"), 250, 1, 0, 2, false, true);

	for (int i = 0; i < FruitTrees::FruitAmount; i++) {
		const FruitTrees::Fruit fruit = (FruitTrees::Fruit)i;
		const Structs::ButtonPos pos = this->rowPos(i);

		drawRectangle(pos.x, pos.y, pos.w, pos.h, DARK_GRAY, false, true);
		drawOutline(pos.x + 6, pos.y + 5, 12, 12, WHITE, false, true);
		if (this->settings.counted[i]) drawRectangle(pos.x + 8, pos.y + 7, 8, 8, GREEN, false, true);

		printText(Lang::get(fruitNames[i]), pos.x + 26, pos.y + 3, false, true);
		printText(Lang::get("FRUIT_TREES") + std::to_string(this->trees.trees(fruit)), pos.x + 90, pos.y + 3, false, true);
		printTextMaxW(std::to_string(FruitTrees::price(fruit, this->settings.native)) + (i == this->settings.native ? " " + Lang::get("FRUIT_NATIVE") : ""), 80, 1, pos.x + 156, pos.y + 3, false, true);

		if (i == this->selection) {
			drawOutline(pos.x, pos.y, pos.w, pos.h, RED, false, true);
			drawOutline(pos.x + 1, pos.y + 1, pos.w - 2, pos.h - 2, RED, false, true);
		}
	}

	printTextCenteredMaxW(Lang::get("FRUIT_CONTROLS"), 224, 1, -12, 174, false, true);
}

void FruitCalculator::Draw(void) const {
	Gui::DrawTop(true);
	Gui::DrawBottom(true);
	this->DrawReport();
	this->DrawFruits();
}

void FruitCalculator::recount() {
	this->report = this->trees.report(this->settings.counted, this->settings.native);
	this->changed = false;
}

void FruitCalculator::updateReport() {
	redrawLayer(true, [this] { this->DrawReport(); });
}

void FruitCalculator::updateFruits() {
	redrawLayer(false, [this] { this->DrawFruits(); });
}

/* The numbers stay until X is pressed, only tell that they are old now. */
void FruitCalculator::settingsChanged() {
	drawSmooth([this] {
		this->updateFruits();

		if (!this->changed) {
			this->changed = true;
			this->updateReport();
		}
	});
}

void FruitCalculator::Logic(u16 hDown, touchPosition touch) {
	const u16 held = keysDownRepeat();

	if (hDown & KEY_B) {
		Gui::screenBack();
		Gui::DrawScreen();
		Gui::showPointer(true);
		updatePointer = true;
		return;
	}

	/* Select this fruit or not. */
	if (hDown & KEY_A) {
		this->settings.counted[this->selection] = !this->settings.counted[this->selection];
		this->settingsChanged();
		return;
	}

	/* Count the selected fruits. */
	if (hDown & KEY_X) {
		this->recount();
		this->updateReport();
		return;
	}

	/* Set the native fruit, or unset it again. Coconuts are never native. */
	if ((hDown & KEY_Y) && this->selection != FruitTrees::Coconut) {
		this->settings.native = this->settings.native == this->selection ? -1 : this->selection;
		this->settingsChanged();
		return;
	}

	if (hDown & KEY_TOUCH) {
		for (int i = 0; i < FruitTrees::FruitAmount; i++) {
			if (touching(touch, this->rowPos(i))) {
				this->selection = i;
				this->settings.counted[i] = !this->settings.counted[i];
				this->settingsChanged();
				return;
			}
		}
	}

	if ((held & KEY_DOWN) && this->selection < FruitTrees::FruitAmount - 1) {
		this->selection++;
		this->updateFruits();

	} else if ((held & KEY_UP) && this->selection > 0) {
		this->selection--;
		this->updateFruits();
	}
}
