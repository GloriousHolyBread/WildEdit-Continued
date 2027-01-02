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

#include "textureMemory.hpp"

#include <algorithm>

void Mesh::draw() const {
	for (size_t i = 0; i < this->model.parts.size() && i < this->textures.size(); i++) {
		const NitroModel::Part &part = this->model.parts[i];
		GFX_TEX_FORMAT = this->textures[i];
		GFX_PAL_FORMAT = this->palettes[i];
		GFX_DIFFUSE_AMBIENT = part.diffuseAmbient;
		GFX_SPECULAR_EMISSION = 0x7FFF << 16; // Some parts have light instead of colors, always make them fully bright.
		glPolyFmt(part.polyFormat);
		glCallList(part.commands.data());
	}
}

TextureMemory::TextureMemory() : bankB(BankSize), bankD(BankSize), bankE(PaletteSize) { }

/* const u32 format: The same as GFX_TEX_FORMAT. */
static int textureType(u32 format) { return (format >> 26) & 7; }

static u32 textureSize(u32 format) {
	static constexpr u8 bits[] = { 0, 8, 2, 4, 8, 2, 8, 16 };
	return (8 << ((format >> 20) & 7)) * (8 << ((format >> 23) & 7)) * bits[textureType(format)] / 8;
}

bool TextureMemory::addTexture(const NitroTextures &set, const std::string &name, u32 &format) {
	const auto known = this->textures.find({ &set, name });
	if (known != this->textures.end()) {
		format = known->second;
		return true;
	}

	const auto found = set.textureFormats.find(name);
	if (found == set.textureFormats.end()) return false;

	const u32 start = (found->second & 0xFFFF) * 8, size = textureSize(found->second);
	u32 position;

	if (textureType(found->second) == GL_COMPRESSED) {
		if (start + size > set.compressed.size() || (start + size) / 2 > set.compressedInfo.size()) return false;
		if (size > this->normalStart - this->compressedEnd) return false;

		position = this->compressedEnd;
		this->compressedEnd += size;
		std::copy_n(set.compressed.begin() + start, size, this->bankB.begin() + position);
		std::copy_n(set.compressedInfo.begin() + start / 2, size / 2, this->bankD.begin() + position / 2);

	} else {
		if (size == 0 || start + size > set.textures.size()) return false;

		if (size <= BankSize - this->normalEnd) {
			std::copy_n(set.textures.begin() + start, size, this->bankD.begin() + this->normalEnd);
			position = BankSize + this->normalEnd;
			this->normalEnd += size;

		} else if (size <= this->normalStart - this->compressedEnd) {
			this->normalStart -= size;
			position = this->normalStart;
			std::copy_n(set.textures.begin() + start, size, this->bankB.begin() + position);

		} else return false;
	}

	format = (found->second & 0xFFFF0000) | position / 8;
	this->textures[{ &set, name }] = format;
	return true;
}

bool TextureMemory::addPalette(const NitroTextures &set, const std::string &name, u32 textureFormat, u32 &format) {
	const auto found = set.paletteOffsets.find(name);
	if (found == set.paletteOffsets.end() || found->second >= set.palettes.size()) return false;

	const auto known = this->palettes.find({ &set, name });
	u32 position;

	if (known != this->palettes.end()) {
		position = known->second;

	} else {
		/* It ends where the next one starts. */
		u32 end = set.palettes.size();
		for (const auto &other : set.paletteOffsets) {
			if (other.second > found->second) end = std::min(end, other.second);
		}

		const u32 size = end - found->second;
		if (size > PaletteSize - this->paletteEnd) return false;

		position = this->paletteEnd;
		std::copy_n(set.palettes.begin() + found->second, size, this->bankE.begin() + position);
		this->paletteEnd = std::min((position + size + 15) & ~15, PaletteSize);
		this->palettes[{ &set, name }] = position;
	}

	format = position / (textureType(textureFormat) == GL_RGB4 ? 8 : 16);
	return true;
}

void TextureMemory::copy() const {
	const auto send = [](const std::vector<u8> &data, u32 start, u32 end, u16 *bank) {
		if (start >= end) return;
		DC_FlushRange(data.data() + start, end - start);
		dmaCopyWords(3, data.data() + start, (u8 *)bank + start, end - start);
	};

	vramSetBankB(VRAM_B_LCD);
	vramSetBankD(VRAM_D_LCD);
	vramSetBankE(VRAM_E_LCD);

	send(this->bankB, 0, this->compressedEnd, VRAM_B);
	send(this->bankB, this->normalStart, BankSize, VRAM_B);
	send(this->bankD, 0, this->compressedEnd / 2, VRAM_D);
	send(this->bankD, BankSize / 2, this->normalEnd, VRAM_D);
	send(this->bankE, 0, this->paletteEnd, VRAM_E);

	vramSetBankB(VRAM_B_TEXTURE_SLOT0);
	vramSetBankD(VRAM_D_TEXTURE_SLOT1);
	vramSetBankE(VRAM_E_TEX_PALETTE);
}
