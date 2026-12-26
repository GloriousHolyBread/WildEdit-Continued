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

#include "fruitTrees.hpp"

/* Item ID of each fruit's sapling. The other stages follow it. */
static constexpr u16 firstIDs[FruitTrees::FruitAmount] = {
	0x37, // Apple.
	0x3F, // Orange.
	0x47, // Pear.
	0x2F, // Peach.
	0x4F, // Cherry.
	0xC8  // Coconut.
};

FruitTrees::FruitTrees(const Town &town) {
	for (int i = 0; i < 4096; i++) {
		const u16 id = town.item(i)->id();
		const int fruit = fruitOf(id);

		if (fruit != -1) this->counts[fruit][id - firstIDs[fruit]]++;
	}
}

int FruitTrees::fruitOf(u16 id) {
	for (int fruit = 0; fruit < FruitAmount; fruit++) {
		if (id >= firstIDs[fruit] && id < firstIDs[fruit] + StageAmount) return fruit;
	}

	return -1;
}

int FruitTrees::trees(Fruit fruit) const {
	int amount = 0;
	for (int count : this->counts[fruit]) amount += count;

	return amount;
}

FruitTrees::Report FruitTrees::report(const bool (&counted)[FruitAmount], int native) const {
	Report result;
	int harvest = 0, harvestGrown = 0; // Bells for picking every tree once.

	for (int i = 0; i < FruitAmount; i++) {
		if (!counted[i]) continue;

		const Fruit fruit = (Fruit)i;
		const int fruits = fruitsPerTree(fruit), bells = fruits * price(fruit, native);

		for (int stage = 0; stage < StageAmount; stage++) {
			const int count = this->counts[i][stage];

			result.stages[stage] += count;
			result.trees += count;
			harvestGrown += count * bells;
			if (stage >= WithFruit) harvest += count * bells;
		}

		result.readyFruits += this->counts[i][WithFruit] * fruits;
		result.readyBells += this->counts[i][WithFruit] * bells;
	}

	result.bellsPerDay = harvest / RegrowDays;
	result.bellsPerDayGrown = harvestGrown / RegrowDays;
	return result;
}
