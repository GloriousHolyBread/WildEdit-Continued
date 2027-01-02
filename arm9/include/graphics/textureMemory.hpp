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

#ifndef _WILDEDIT_TEXTURE_MEMORY_HPP
#define _WILDEDIT_TEXTURE_MEMORY_HPP

#include "nitroModel.hpp"
#include <map>
#include <nds.h>
#include <string>
#include <utility>
#include <vector>

/* A model with the values the 3D chip needs to find its textures. */
struct Mesh {
	NitroModel model;
	std::vector<u32> textures, palettes; // One for each part of the model.

	void draw() const;
};

/* Collects everything for the texture memory, so it can be copied there at once.
	It uses bank B and D (128 KB each) for the textures and bank E (64 KB) for the palettes. */
class TextureMemory {
public:
	TextureMemory();

	/* Get the values for the 3D chip, the texture or palette is added if it's new. They return false if it doesn't exist or doesn't fit.
		The sets have to exist until everything is added. */
	bool addTexture(const NitroTextures &set, const std::string &name, u32 &format);
	bool addPalette(const NitroTextures &set, const std::string &name, u32 textureFormat, u32 &format);

	/* Copy everything to the VRAM. The 3D chip can't use the banks while this is done. */
	void copy() const;
private:
	static constexpr u32 BankSize = 128 * 1024, PaletteSize = 64 * 1024;

	using Name = std::pair<const NitroTextures *, std::string>;
	std::map<Name, u32> textures, palettes;

	std::vector<u8> bankB, bankD, bankE;

	/* Compressed textures have to be in bank B, with their colors at half of that position in bank D.
		The others go to the 2nd half of bank D, and to the end of bank B if that's full. */
	u32 compressedEnd = 0, normalStart = BankSize, normalEnd = BankSize / 2, paletteEnd = 0;
};

#endif
