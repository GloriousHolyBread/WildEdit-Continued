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

#ifndef _WILDEDIT_ACRE_INFO_HPP
#define _WILDEDIT_ACRE_INFO_HPP

#include <string>
#include <vector>

/* Names and categories for the acre types, based on what their pictures show. */
namespace AcreInfo {
	constexpr int Amount = 131; // Acre IDs 0 - 130.

	enum Filter { All, River, BigPond, SmallPond, Fork, Waterfall, Building, Beach, Grass, Border, FilterAmount };

	bool matches(int id, Filter filter);
	std::vector<int> list(Filter filter); // All acre IDs matching the filter.

	std::string name(int id);
	std::string filterName(Filter filter);
};

#endif
