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

#ifndef _WILDEDIT_GAME_ROM_HPP
#define _WILDEDIT_GAME_ROM_HPP

#include <cstdio>
#include <nds.h>
#include <string>
#include <vector>

/* Reads files from the user's own dump of the game. Nothing of the game is part of WildEdit. */
class GameRom {
public:
	GameRom() { };
	~GameRom() { this->close(); };
	GameRom(const GameRom &) = delete;
	GameRom &operator=(const GameRom &) = delete;

	/* Search the SD card for a dump and open it. */
	bool find();

	/* const std::string &path is the path of the dump. Returns false if it isn't Animal Crossing: Wild World. */
	bool open(const std::string &path);
	void close();

	/* Read and decompress a file of the game, like "/bg/a0/0000.arc". It's empty if that failed. */
	std::vector<u8> read(const std::string &path);

	/* Get the files inside of an archive (.arc). */
	static std::vector<std::vector<u8>> unpack(const std::vector<u8> &archive);
private:
	FILE *file = nullptr;
	u32 size = 0, nameTable = 0, nameTableSize = 0, fileTable = 0, fileTableSize = 0;

	bool readAt(u32 offset, void *buffer, u32 length);
	int findEntry(int folder, const std::string &name, bool isFolder);
};

#endif
