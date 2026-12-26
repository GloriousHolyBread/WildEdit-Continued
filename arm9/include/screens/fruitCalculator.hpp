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

#ifndef _WILDEDIT_FRUIT_CALCULATOR_HPP
#define _WILDEDIT_FRUIT_CALCULATOR_HPP

#include "fruitTrees.hpp"
#include "screenCommon.hpp"
#include "structs.hpp"
#include "Town.hpp"

class FruitCalculator : public Screen {
public:
	/* Kept by the Town Editor, so they stay the same no matter where the calculator is opened from. */
	struct Settings {
		bool counted[FruitTrees::FruitAmount] = { true, true, true, true, true, true };
		int native = -1; // The town's own fruit, it isn't known where the save stores it.
	};

	void Draw(void) const override;
	void Logic(u16 hDown, touchPosition touch) override;
	FruitCalculator(const Town &town, Settings &settings) : trees(town), settings(settings) { this->recount(); };
private:
	const FruitTrees trees;
	Settings &settings;
	int selection = 0;
	FruitTrees::Report report; // The numbers on the top screen.
	bool changed = false; // The selection changed since the last count.

	Structs::ButtonPos rowPos(int row) const { return { 8, 24 + row * 24, 240, 22 }; }
	void DrawReport(void) const;
	void DrawFruits(void) const;
	void recount();
	void updateReport();
	void updateFruits();
	void settingsChanged();
};

#endif
