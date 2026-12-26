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

#ifndef _WILDEDIT_ITEM_FINDER_HPP
#define _WILDEDIT_ITEM_FINDER_HPP

#include "fruitCalculator.hpp"
#include "screenCommon.hpp"
#include "structs.hpp"
#include "Town.hpp"
#include <vector>

/* Counts the items of the town and shows where they are. */
class ItemFinder : public Screen {
public:
	void Draw(void) const override;
	void Logic(u16 hDown, touchPosition touch) override;
	ItemFinder(std::unique_ptr<Town> &refTown, FruitCalculator::Settings &fruitSettings);
private:
	enum Page { Main, Fruits, PageAmount };
	static constexpr int MaxGroups = 8, CalculatorRow = FruitTrees::FruitAmount;

	std::unique_ptr<Town> &town;
	FruitCalculator::Settings &fruitSettings;
	u16 ids[4096];
	s8 group[PageAmount][4096]; // The group of each tile, -1 if it has none.
	int found[PageAmount][MaxGroups];

	int page = Main;
	int selection[PageAmount] = { 0, 0 };
	bool kept[PageAmount][MaxGroups] = { { false }, { true, true, true, true, true, true } }; // Stays on the map without being selected.

	/* Stepping through the found tiles. */
	bool locating = false;
	std::vector<int> spots;
	int spot = 0;

	int frame = 0;
	bool childOpen = false; // Another screen was opened from here.

	int selected() const { return this->selection[this->page]; }
	int groupAmount() const { return this->page == Main ? 8 : (int)FruitTrees::FruitAmount; }
	int rowAmount() const { return this->page == Main ? 8 : CalculatorRow + 1; }
	bool visible(int g) const { return g == this->selected() || (!this->locating && this->kept[this->page][g]); }
	Structs::ButtonPos rowPos(int row) const { return { 8, 22 + row * 18, 240, 17 }; }

	void scan();
	void findSpots();
	void returned();
	void openCalculator();
	void openEditor();

	void setColors(bool flash) const;
	void DrawMap(void) const;
	void DrawMarks(void) const;
	void DrawPanel(void) const;
	void DrawList(void) const;
	void DrawSpotAcre(void) const;
	void DrawSpot(void) const;
	void DrawSpotInfo(void) const;
	void update();
	void moveSpot(int amount);

	void ListLogic(u16 hDown, touchPosition touch);
	void SpotLogic(u16 hDown);
};

#endif
