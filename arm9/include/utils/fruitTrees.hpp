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

#ifndef _WILDEDIT_FRUIT_TREES_HPP
#define _WILDEDIT_FRUIT_TREES_HPP

#include "Town.hpp"

/* Counts the fruit trees of a town and estimates what they earn. Only reads the town. */
class FruitTrees {
public:
	enum Fruit { Apple, Orange, Pear, Peach, Cherry, Coconut, FruitAmount };

	/* Same order as the item IDs of each tree. */
	enum Stage { Sapling, Small, Medium, Large, WithFruit, Regrowing1, Regrowing2, Regrowing3, StageAmount };

	/* Estimates, the save doesn't contain these. */
	static constexpr int NativePrice = 100, ForeignPrice = 500, RegrowDays = 3;

	struct Report {
		int stages[StageAmount] = { 0 };
		int trees = 0;
		int readyFruits = 0;
		int readyBells = 0;
		int bellsPerDay = 0; // From the trees which are fully grown.
		int bellsPerDayGrown = 0; // Once the young trees are fully grown too.
	};

	FruitTrees(const Town &town);

	int trees(Fruit fruit) const;
	Report report(const bool (&counted)[FruitAmount], int native) const; // native: A Fruit or -1 if unknown.

	static int fruitOf(u16 id); // The Fruit of a tree's item ID or -1.
	static int price(Fruit fruit, int native) { return fruit == native ? NativePrice : ForeignPrice; }
	static int fruitsPerTree(Fruit fruit) { return fruit == Coconut ? 2 : 3; }
private:
	int counts[FruitAmount][StageAmount] = { { 0 } };
};

#endif
