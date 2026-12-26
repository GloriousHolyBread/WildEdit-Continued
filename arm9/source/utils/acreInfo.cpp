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

#include "acreInfo.hpp"
#include "lang.hpp"

namespace {
	constexpr int bit(AcreInfo::Filter filter) { return 1 << filter; }

	constexpr int RIVER = bit(AcreInfo::River), BIG_POND = bit(AcreInfo::BigPond), SMALL_POND = bit(AcreInfo::SmallPond),
		FORK = bit(AcreInfo::Fork), WATERFALL = bit(AcreInfo::Waterfall), BUILDING = bit(AcreInfo::Building),
		BEACH = bit(AcreInfo::Beach), GRASS = bit(AcreInfo::Grass), BORDER = bit(AcreInfo::Border);

	struct AcreRange {
		int last; // Last ID of the range, it starts after the previous one.
		int flags;
		const char *name;
		const char *sides; // The sides of the acre the river touches.
	};

	constexpr AcreRange ranges[] = {
		{ 1, RIVER | FORK, "ACRE_FORK", "N-E-S" },
		{ 5, RIVER | FORK, "ACRE_FORK", "E-S-W" },
		{ 7, RIVER | FORK, "ACRE_FORK", "N-E-W" },
		{ 9, RIVER | FORK, "ACRE_FORK", "N-S-W" },
		{ 12, BORDER, "ACRE_BORDER", "" },
		{ 13, RIVER | WATERFALL | BORDER, "ACRE_BORDER_FALL", "" },
		{ 14, BORDER, "ACRE_BORDER", "" },
		{ 15, BORDER, "ACRE_BORDER_SEA", "" },
		{ 16, BORDER, "ACRE_BORDER", "" },
		{ 17, BORDER, "ACRE_BORDER_SEA", "" },
		{ 19, BORDER, "ACRE_BORDER", "" },
		{ 23, GRASS, "ACRE_GRASS", "" },
		{ 25, SMALL_POND, "ACRE_SMALL_POND", "" },
		{ 27, BUILDING, "ACRE_PLOT", "" },
		{ 28, BUILDING | SMALL_POND, "ACRE_PLOT_POND", "" },
		{ 30, BUILDING, "ACRE_PLOT", "" },
		{ 31, BUILDING | SMALL_POND, "ACRE_PLOT_POND", "" },
		{ 33, BUILDING, "ACRE_PLOT", "" },
		{ 34, BUILDING | SMALL_POND, "ACRE_PLOT_POND", "" },
		{ 36, BUILDING, "ACRE_PLOT", "" },
		{ 37, BUILDING | SMALL_POND, "ACRE_PLOT_POND", "" },
		{ 40, BUILDING, "ACRE_PLOT_BIG", "" },
		{ 44, BEACH, "ACRE_BEACH", "" },
		{ 52, RIVER | BEACH, "ACRE_MOUTH", "N" },
		{ 56, RIVER | BEACH, "ACRE_BEACH_RIVER", "N-E" },
		{ 60, RIVER | BEACH, "ACRE_MOUTH", "W" },
		{ 64, RIVER | BEACH, "ACRE_BEACH_RIVER", "N-W" },
		{ 68, RIVER | BEACH, "ACRE_MOUTH", "E" },
		{ 69, BORDER, "ACRE_SEA", "" },
		{ 73, RIVER | WATERFALL, "ACRE_WATERFALL", "N-S" },
		{ 79, RIVER, "ACRE_RIVER", "N-S" },
		{ 81, RIVER | BIG_POND, "ACRE_BIG_POND", "N-S" },
		{ 87, RIVER, "ACRE_RIVER", "E-W" },
		{ 89, RIVER | BIG_POND, "ACRE_BIG_POND", "E-W" },
		{ 95, RIVER, "ACRE_RIVER", "E-W" },
		{ 97, RIVER | BIG_POND, "ACRE_BIG_POND", "E-W" },
		{ 103, RIVER, "ACRE_RIVER", "N-E" },
		{ 105, RIVER | BIG_POND, "ACRE_BIG_POND", "N-E" },
		{ 111, RIVER, "ACRE_RIVER", "S-W" },
		{ 113, RIVER | BIG_POND, "ACRE_BIG_POND", "S-W" },
		{ 119, RIVER, "ACRE_RIVER", "N-W" },
		{ 121, RIVER | BIG_POND, "ACRE_BIG_POND", "N-W" },
		{ 127, RIVER, "ACRE_RIVER", "E-S" },
		{ 129, RIVER | BIG_POND, "ACRE_BIG_POND", "E-S" },
		{ 130, GRASS, "ACRE_GRASS", "" }
	};

	const AcreRange *find(int id) {
		if (id < 0) return nullptr;

		for (const AcreRange &range : ranges) {
			if (id <= range.last) return &range;
		}

		return nullptr;
	}
}

bool AcreInfo::matches(int id, Filter filter) {
	const AcreRange *range = find(id);

	return range && (filter == All || (range->flags & bit(filter)));
}

std::vector<int> AcreInfo::list(Filter filter) {
	std::vector<int> ids;

	for (int id = 0; id < Amount; id++) {
		if (matches(id, filter)) ids.push_back(id);
	}

	return ids;
}

std::string AcreInfo::name(int id) {
	const AcreRange *range = find(id);
	if (!range) return "???";

	const std::string sides = range->sides;
	return Lang::get(range->name) + (sides.empty() ? "" : " " + sides);
}

std::string AcreInfo::filterName(Filter filter) {
	static const char *const names[FilterAmount] = {
		"FILTER_ALL", "FILTER_RIVER", "FILTER_BIG_POND", "FILTER_SMALL_POND", "FILTER_FORK",
		"FILTER_WATERFALL", "FILTER_BUILDING", "FILTER_BEACH", "FILTER_GRASS", "FILTER_BORDER"
	};

	return filter < FilterAmount ? Lang::get(names[filter]) : "???";
}
