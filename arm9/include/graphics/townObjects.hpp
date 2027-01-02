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

#ifndef _WILDEDIT_TOWN_OBJECTS_HPP
#define _WILDEDIT_TOWN_OBJECTS_HPP

#include "gameRom.hpp"
#include "Sav.hpp"
#include "textureMemory.hpp"
#include "Town.hpp"
#include <array>
#include <map>
#include <string>
#include <vector>

/* The looks of the town during a year, the game changes to the next one on 22 days. */
struct TownDate {
	static constexpr int Amount = 22;

	/* The first day of each one. */
	static int month(int date);
	static int day(int date);

	static int today();

	/* Which ground textures are used, 'a' to 'l'. */
	static char ground(int date);
	static bool snow(int date);
};

/* Everything that stands or lies on the land of the town: trees, flowers, items, buildings... */
class TownObjects {
public:
	struct Object {
		const Mesh *mesh;
		float x, ground; // From the left of the town and how high the ground is. 2 units are a tile.
		float y = 0, z = 0; // Above the ground and from the middle of its row.
		enum { Flat, Tree, Building } shape = Flat; // Flat ones are always seen well from above.
	};

	static constexpr int Rows = 6 * 16;

	/* Load everything that's in the town. const std::vector<u8> (&ground)[36]: The kind of ground of all tiles for each acre. */
	void load(GameRom &rom, TextureMemory &memory, const Sav &save, const std::array<std::vector<u8>, 36> &ground, int date);

	/* bool small: Flowers, items and everything else that isn't a tree or a building. */
	const std::vector<Object> &row(int index, bool small) const { return (small ? this->smallRows : this->rows)[index]; }
private:
	/* Where the parts of something are in the game. */
	struct Source {
		std::string model, name; // The file and which model of it, or the first one.
		std::vector<std::string> textures; // They are in the same file as the model if it's empty.
		std::string palettes; // They are in the same file as the textures if it's empty.
		std::string palette; // Use this one for everything.
		int color = -1; // Use the palette with this number.
	};

	/* Only needed while loading. */
	struct Loader;

	std::map<std::string, Mesh> meshes;
	std::array<std::vector<Object>, Rows> rows, smallRows;

	static const Mesh *load(Loader &loader, const Source &source);
	void add(Loader &loader, u16 id, bool buried, int column, int row, float height);
	void addTree(Loader &loader, u16 id, int column, int row, float height);
	void addBuilding(Loader &loader, u16 id, int column, int row);
};

#endif
