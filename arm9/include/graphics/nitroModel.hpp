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

#ifndef _WILDEDIT_NITRO_MODEL_HPP
#define _WILDEDIT_NITRO_MODEL_HPP

#include <map>
#include <nds.h>
#include <string>
#include <vector>

/* A 3D model of the game (.nsbmd). Only what's needed for models that don't move. */
struct NitroModel {
	/* Everything that uses the same texture. */
	struct Part {
		std::string texture, palette;
		u32 polyFormat, textureFlags, diffuseAmbient;
		std::vector<u32> commands; // For glCallList, the first one is the amount.
	};

	std::vector<Part> parts;
	s32 scale = 0;

	/* For a model that is drawn as it is. Returns false if it isn't a valid one. */
	bool load(const std::vector<u8> &data);

	/* For a model with parts that can move, like the doors of a house. They are put to where they belong.
		const std::string &name: Which model of the file, the first one if it's empty. */
	bool loadPosed(const std::vector<u8> &data, const std::string &name = "");

	/* How far it reaches from its middle, only for loadPosed. */
	float reach = 0;
};

/* A set of textures of the game (.nsbtx). */
struct NitroTextures {
	std::vector<u8> compressed, compressedInfo, textures, palettes;
	std::map<std::string, u32> textureFormats; // Same as GFX_TEX_FORMAT, the offset is for compressed or textures.
	std::map<std::string, u32> paletteOffsets; // In bytes.

	/* Returns false if it isn't a valid texture set. */
	bool load(const std::vector<u8> &data);
};

#endif
