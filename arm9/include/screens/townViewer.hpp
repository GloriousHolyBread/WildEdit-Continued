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

#ifndef _WILDEDIT_TOWN_VIEWER_HPP
#define _WILDEDIT_TOWN_VIEWER_HPP

#include "gameRom.hpp"
#include "screenCommon.hpp"
#include "textureMemory.hpp"
#include "Town.hpp"
#include "townObjects.hpp"
#include <array>
#include <map>
#include <memory>
#include <vector>

/* Shows the town in 3D like the game does, with the models from a dump of the game. */
class TownViewer : public Screen {
public:
	void Draw(void) const override;
	void Logic(u16 hDown, touchPosition touch) override;
	TownViewer(const std::unique_ptr<Town> &refTown);
	~TownViewer();

	/* Load everything and prepare the 3D mode. If it isn't Ok, the screen can't be used. */
	enum class Result { Ok, NoDump, BadDump };
	Result load();

	/* Turn on the 3D picture, once the screen is drawn. */
	void show();
private:
	static constexpr int Size = 6, Zooms = 5; // A town has 6x6 acres with the border.

	GameRom rom;
	std::map<int, Mesh> land; // Every acre type is only loaded once.
	std::array<std::vector<u8>, Size * Size> ground; // What kind of ground each tile is.
	std::unique_ptr<TownObjects> objects;
	int acres[Size * Size];
	int grass;

	/* The point of the town in the middle of the screen, in 3D units. */
	float x = 3 * 32, y = 3 * 32;
	int date, zoom = 3;

	bool active = false;
	u32 oldTop = 0, oldBottom = 0; // Display settings of the other screens.
	std::vector<u8> sprites; // The bottom sprites are overwritten by textures.

	int column() const { return (int)this->x / 32; }
	int row() const { return (int)this->y / 32; }

	bool loadAcre(int index);
	bool loadDate(int newDate);
	void start();
	void stop();

	void DrawMarker(u8 color) const;
	void DrawInfo() const;
	void DrawScene() const;
};

#endif
